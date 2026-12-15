/* d8_vesa.c -- the display layer on Direct3D 8: the adapters and their display modes, the adapter / mode dialog of
   d8_resource.dll with the choice kept as "d8_Guid" / "d8_Mode" under "d8_vesa", the device, the gamma ramp, a
   vertex buffer of lines (dd_Line) and the pixel format helpers (dd_RGB, dd_SplitRGB). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include <d3d8.h>
#include <d3dx8.h>
#include "txt_views.h"
#include "d8_vesa.h"
#include "err.h"
#include "mem.h"
#include "reg.h"
#include "txt.h"
#include "sdl3_platform.h"
#include "dd_image.h"

/* copies size bytes from src to var */
#define D8_COPY_TO(var, src, size) { memcpy((void *)(var), (src), (size)); }

static int d8_LastAdapter = -1;                     /* the dialog's adapter whose modes are listed */
static int dd_NumLineVerts = -1;                    /* -1 outside dd_BeginLines .. dd_EndLines */
static float d8_GammaGain[3] = {1.0f, 1.0f, 1.0f};
static float d8_Gamma[3] = {1.0f, 1.0f, 1.0f};

static const char d8_FormatNames[12][12] = {"R8G8B8",   "A8R8G8B8", "X8R8G8B8", "R5G6B5",
                                            "X1R5G5B5", "A1R5G5B5", "A4R4G4B4", "R3G3B2",
                                            "",         "A8R3G3B2", "X4R4G4B4", "A2B10G10R10"};
static const UINT d8_FormatBitCounts[12] = {24, 32, 32, 16, 16, 16, 16, 8, 0, 16, 16, 32};

static D8ADAPTER *d8_Adapters = NULL;
static HWND d8_ModeCombo = NULL;              /* dialog item 103 */
static HWND d8_AdapterCombo = NULL;           /* dialog item 102 */
LPDIRECT3D8 d8_D3D = NULL;
LPDIRECT3DDEVICE8 d8_Device = NULL;
static LPD3DXFONT d8_Font = NULL;
static UINT d8_NumAdapters = 0;
static char d8_ModeByCaller = 0;              /* the dialog picks the adapter only */
static D8LINEVERTEX *dd_LineVerts = NULL;     /* locked by dd_BeginLines */
static LPDIRECT3DVERTEXBUFFER8 dd_LineBuffer = NULL;
static float d8_GammaOffset[3] = {0};

/* dd_Flip's sharp scaling (d8_PresentScaled), the port's: all of it in the default pool, freed before a Reset */
typedef struct D8SCALERVERTEX { /* D3DFVF_XYZRHW | D3DFVF_TEX1 */
  float x, y, z, rhw, u, v;
} D8SCALERVERTEX;
static LPDIRECT3DTEXTURE8 d8_ScalerSrc = NULL;       /* a copy of the back buffer */
static LPDIRECT3DTEXTURE8 d8_ScalerUp = NULL;        /* d8_ScalerSrc blown up by a whole factor, point sampled */
static LPDIRECT3DSWAPCHAIN8 d8_ScalerChain = NULL;   /* the window's client area size: what is presented */
static DWORD d8_ScalerBlock = 0;                     /* a state block: the game's states kept over the passes */
static UINT d8_ScalerW, d8_ScalerH, d8_ScalerUpW, d8_ScalerUpH, d8_ScalerCW, d8_ScalerCH;
static char d8_ScalerFailed = 0;                     /* Direct3D refused a step: Present's stretch until a Reset */

/* dd_PresentImage's image (a movie's frame), the port's: managed, so it outlives a Reset */
static LPDIRECT3DTEXTURE8 d8_Image = NULL;
static UINT d8_ImageW, d8_ImageH;

static void d8_FreeScaler(void) {
  if (d8_ScalerSrc)
    d8_ScalerSrc->lpVtbl->Release(d8_ScalerSrc);
  if (d8_ScalerUp)
    d8_ScalerUp->lpVtbl->Release(d8_ScalerUp);
  if (d8_ScalerChain)
    d8_ScalerChain->lpVtbl->Release(d8_ScalerChain);
  if (d8_ScalerBlock && d8_Device)
    d8_Device->lpVtbl->DeleteStateBlock(d8_Device, d8_ScalerBlock);
  d8_ScalerSrc = NULL;
  d8_ScalerUp = NULL;
  d8_ScalerChain = NULL;
  d8_ScalerBlock = 0;
}

ULONG d8_RefCount;
D3DDEVTYPE d8_DevType;
HWND d8_DevWindow;
D3DCAPS8 d8_D3DCaps;
D3DPRESENT_PARAMETERS d8_PresParams;
D3DDISPLAYMODE d8_DisplayMode;

/* frees every adapter */
void d8_FreeAdapters(void) {
  while (d8_NumAdapters > 0)
    d8_RemoveAdapter(0);
}
/* frees adapter i and its modes and closes the gap */
void d8_RemoveAdapter(UINT i) {
  mem_Free(d8_Adapters[i].modes);
  d8_Adapters[i].modes = NULL;
  if (--d8_NumAdapters) {
    mem_Free(d8_Adapters[i].modes);
    d8_Adapters[i].modes = NULL;
    memmove(&d8_Adapters[i], &d8_Adapters[i + 1], (d8_NumAdapters - i) * sizeof(D8ADAPTER));
  } else {
    mem_Free(d8_Adapters);
    d8_Adapters = NULL;
  }
}
/* lists the adapters with their HAL caps and the display modes of at least w x h that the HAL
   renders (windowed: in the desktop's format), each with a depth format if the HAL has no hidden surface removal
   (RefreshRate: D32, D24X8 or D16); drops duplicates, sorts the modes and drops the adapters without one */
UINT d8_EnumAdapters(UINT w, UINT h, unsigned char windowed) {
  D3DDISPLAYMODE cur;
  UINT a, m, k;
  char zbuf;

  if (!d8_D3D)
    d8_D3D = Direct3DCreate8(D3D_SDK_VERSION);
  if (d8_D3D) {
    while (d8_NumAdapters > 0)
      d8_RemoveAdapter(0);
    d8_NumAdapters = d8_D3D->lpVtbl->GetAdapterCount(d8_D3D);
    d8_Adapters = mem_Alloc(d8_NumAdapters * sizeof(D8ADAPTER), "dd:AdapterInfo");
    for (a = 0; a < d8_NumAdapters; a++) {
      d8_D3D->lpVtbl->GetAdapterIdentifier(d8_D3D, a, D3DENUM_NO_WHQL_LEVEL, &d8_Adapters[a].id);
      d8_D3D->lpVtbl->GetDeviceCaps(d8_D3D, a, D3DDEVTYPE_HAL, &d8_Adapters[a].caps);
      d8_D3D->lpVtbl->GetAdapterDisplayMode(d8_D3D, a, &cur);
      zbuf = !(d8_Adapters[a].caps.RasterCaps & D3DPRASTERCAPS_ZBUFFERLESSHSR);
      d8_Adapters[a].nModes = d8_D3D->lpVtbl->GetAdapterModeCount(d8_D3D, a);
      d8_Adapters[a].modes = mem_Alloc(d8_Adapters[a].nModes * sizeof(D3DDISPLAYMODE), "dd:ModeInfo");
      for (m = 0; m < d8_Adapters[a].nModes; m++)
        d8_D3D->lpVtbl->EnumAdapterModes(d8_D3D, a, m, &d8_Adapters[a].modes[m]);
      for (m = 0; m < d8_Adapters[a].nModes; m++) {
        for (k = m + 1; k < d8_Adapters[a].nModes; k++) {
          if (d8_Adapters[a].modes[m].Format == d8_Adapters[a].modes[k].Format &&
              d8_Adapters[a].modes[m].Width == d8_Adapters[a].modes[k].Width &&
              d8_Adapters[a].modes[m].Height == d8_Adapters[a].modes[k].Height) {
            d8_Adapters[a].nModes--;
            memmove(&d8_Adapters[a].modes[k], &d8_Adapters[a].modes[k + 1],
                    (d8_Adapters[a].nModes - k) * sizeof(D3DDISPLAYMODE));
            k--;
          }
        }
        if (d8_Adapters[a].modes[m].Width >= w && d8_Adapters[a].modes[m].Height >= h &&
            d8_D3D->lpVtbl->CheckDeviceType(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                            d8_Adapters[a].modes[m].Format, windowed) >= 0 &&
            (!windowed || d8_Adapters[a].modes[m].Format == cur.Format)) {
          d8_Adapters[a].modes[m].RefreshRate = 0;
          if (zbuf) {
            if (d8_D3D->lpVtbl->CheckDeviceFormat(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                                  D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D32) >= 0 &&
                d8_D3D->lpVtbl->CheckDepthStencilMatch(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                                       d8_Adapters[a].modes[m].Format, D3DFMT_D32) >= 0)
              d8_Adapters[a].modes[m].RefreshRate = D3DFMT_D32;
            else if (d8_D3D->lpVtbl->CheckDeviceFormat(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                                       D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24X8) >= 0 &&
                     d8_D3D->lpVtbl->CheckDepthStencilMatch(d8_D3D, a, D3DDEVTYPE_HAL,
                                                            d8_Adapters[a].modes[m].Format,
                                                            d8_Adapters[a].modes[m].Format, D3DFMT_D24X8) >= 0)
              d8_Adapters[a].modes[m].RefreshRate = D3DFMT_D24X8;
            /* the original's test (tl:0x418457 jge -> keep, tl:0x41847f jge -> remove): D16 is kept when the
               format check succeeds or the depth-stencil match fails. The keep block lies before the remove
               block (tl:0x418481 keep, tl:0x41849a remove): the format test's jump edge must lead to the match
               test and the match test's to the remove block, which only a goto into the keep arm gives (the `||`
               jumps into the keep block first and lays it out last; negated, nested and two-copy forms too,
               rounds 44 / 66). OURS-FIT: the goto is ours, the flow graph the image's */
            else if (d8_D3D->lpVtbl->CheckDeviceFormat(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                                       D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D16) >= 0) {
            d16:
              d8_Adapters[a].modes[m].RefreshRate = D3DFMT_D16;
            } else {
              if (d8_D3D->lpVtbl->CheckDepthStencilMatch(d8_D3D, a, D3DDEVTYPE_HAL, d8_Adapters[a].modes[m].Format,
                                                         d8_Adapters[a].modes[m].Format, D3DFMT_D16) < 0)
                goto d16;
              d8_Adapters[a].nModes--;
              memmove(&d8_Adapters[a].modes[m], &d8_Adapters[a].modes[m + 1],
                      (d8_Adapters[a].nModes - m) * sizeof(D3DDISPLAYMODE));
              m--;
            }
          }
        } else {
          d8_Adapters[a].nModes--;
          memmove(&d8_Adapters[a].modes[m], &d8_Adapters[a].modes[m + 1],
                  (d8_Adapters[a].nModes - m) * sizeof(D3DDISPLAYMODE));
          m--;
        }
      }
      qsort(d8_Adapters[a].modes, d8_Adapters[a].nModes, sizeof(D3DDISPLAYMODE), d8_CompareModes);
    }
    for (a = 0; a < d8_NumAdapters; a++) {
      if ((windowed && !(d8_Adapters[a].caps.Caps2 & D3DCAPS2_CANRENDERWINDOWED)) || !(d8_Adapters[a].nModes > 0)) {
        d8_RemoveAdapter(a);
        a--;
      }
    }
  }
  return d8_NumAdapters;
}
/* qsort order of the modes: width, height, bits per pixel */
int __cdecl d8_CompareModes(const void *a, const void *b) {
  const D3DDISPLAYMODE *ma = a, *mb = b;

  if (ma->Width < mb->Width)
    return -1;
  if (ma->Width > mb->Width)
    return 1;
  if (ma->Height < mb->Height)
    return -1;
  if (ma->Height > mb->Height)
    return 1;
  if (d8_FormatBits(ma->Format) < d8_FormatBits(mb->Format))
    return -1;
  return d8_FormatBits(ma->Format) > d8_FormatBits(mb->Format);
}
/* bits per pixel of a display format (0 if unknown) */
UINT d8_FormatBits(D3DFORMAT fmt) {
  if (fmt >= D3DFMT_R8G8B8 && fmt <= D3DFMT_A2B10G10R10)
    return d8_FormatBitCounts[fmt - D3DFMT_R8G8B8];
  return 0;
}
/* creates d8_Device on the adapter and mode of the settings (the dialog asks until there are some):
   pick chooses the mode among the adapter's (windowed play), else the mode nearest the stored one; hardware
   vertex processing (pure) if the HAL has 8 lights, else hardware, else software; with triple buffering each
   creation is tried twice (D3D corrects BackBufferCount when it fails) */
char d8_CreateDevice(HWND wnd, int (*pick)(UINT n, D3DDISPLAYMODE *modes), unsigned char windowed, unsigned char triple) {
  D3DDISPLAYMODE mode;
  int adapter;
  int best, d;
  UINT i, sel;
  char hw;

  d8_DevWindow = wnd;
  if (d8_D3D && d8_NumAdapters > 0) {
    adapter = -1;
    d8_ModeByCaller = pick != NULL;
    if (!d8_LoadSettings(&adapter, &mode))
      while (d8_DeviceDialog(0, wnd) && !d8_LoadSettings(&adapter, &mode))
        ;
    if (adapter < 0) {
      adapter = 0;
      mode = d8_Adapters[0].modes[0];
    }
    if (pick) {
      sel = pick(d8_Adapters[adapter].nModes, d8_Adapters[adapter].modes);
      if ((int)sel < 0 || (int)sel >= (int)d8_Adapters[adapter].nModes)
        return 0;
    } else {
      best = 0x40000000;
      for (i = 0; i < d8_Adapters[adapter].nModes; i++) {
        d = (abs(mode.Height - d8_Adapters[adapter].modes[i].Height) +
             abs(mode.Width - d8_Adapters[adapter].modes[i].Width)) * 4 +
            abs(mode.Format - d8_Adapters[adapter].modes[i].Format);
        if (d < best) {
          best = d;
          sel = i;
          if (d == 0)
            break;
        }
      }
    }
    mode = d8_Adapters[adapter].modes[sel];
    d8_PresParams.BackBufferWidth = mode.Width;
    d8_PresParams.MultiSampleType = D3DMULTISAMPLE_NONE;
    d8_PresParams.hDeviceWindow = wnd;
    d8_PresParams.Windowed = windowed;
    d8_PresParams.EnableAutoDepthStencil = mode.RefreshRate != 0;
    d8_PresParams.BackBufferHeight = mode.Height;
    d8_PresParams.AutoDepthStencilFormat = mode.RefreshRate;
    d8_PresParams.BackBufferCount = triple + 1;
    d8_PresParams.Flags = 0;
    d8_PresParams.BackBufferFormat = mode.Format;
    /* COPY: dd_Flip presents into a rectangle of the window (sdl3_GetPresentRect), which Direct3D allows only for a
       copied back buffer, and only one (main_OpenScreen asks for no triple buffering). _VSYNC: a windowed device
       ignores the presentation interval, and the frame rate must stay at the display's as the original's
       exclusive mode (D3DPRESENT_INTERVAL_DEFAULT) kept it: frame-counted motion (the credits' scroll,
       ai_CreditsScreen) runs at the original's speed only then */
    d8_PresParams.SwapEffect = D3DSWAPEFFECT_COPY_VSYNC;
    d8_PresParams.FullScreen_RefreshRateInHz = 0;
    d8_PresParams.FullScreen_PresentationInterval = 0;
    hw = d8_Adapters[adapter].caps.MaxActiveLights >= 8 &&
         (d8_Adapters[adapter].caps.VertexProcessingCaps & D3DVTXPCAPS_DIRECTIONALLIGHTS) &&
         (d8_Adapters[adapter].caps.VertexProcessingCaps & D3DVTXPCAPS_POSITIONALLIGHTS);
    d8_Device = NULL;
    /* no D3DCREATE_PUREDEVICE (the original's first two tries had it): dd_Flip's scaling passes keep the game's
       states in a state block, which a pure device cannot capture */
    if (hw) {
      d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
      if (d8_Device)
        goto ok;
      if (triple) {
        d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
        if (d8_Device)
          goto ok;
      }
      d8_PresParams.BackBufferCount = triple + 1;
      d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
      if (d8_Device)
        goto ok;
      if (triple) {
        d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
        if (d8_Device)
          goto ok;
      }
    }
    d8_PresParams.BackBufferCount = triple + 1;
    d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
    if (d8_Device)
      goto ok;
    if (triple) {
      d8_D3D->lpVtbl->CreateDevice(d8_D3D, adapter, D3DDEVTYPE_HAL, wnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &d8_PresParams, &d8_Device);
      if (d8_Device)
        goto ok;
    }
    return 0;
  ok:
    if (d8_Device) {
      D8_COPY_TO(&d8_D3DCaps, &d8_Adapters[adapter].caps, sizeof(D3DCAPS8));
      if (d8_D3DCaps.MaxActiveLights < 8)
        d8_D3DCaps.MaxActiveLights = 8;
      D8_COPY_TO(&d8_DisplayMode, &mode, sizeof(D3DDISPLAYMODE));
      d8_DevType = D3DDEVTYPE_HAL;
      d8_RestoreObjects();
    }
  }
  return d8_Device != NULL;
}
/* the adapter / mode dialog (resource 101 in d8_resource.dll); 1 if it was shown */
char d8_DeviceDialog(int unused, HWND parent) {
  HINSTANCE lib;

  if (d8_NumAdapters > 0 && (lib = LoadLibrary("d8_resource.dll")) != NULL) {
    DialogBoxParam(lib, MAKEINTRESOURCE(101), parent, d8_DlgProc, 0);
    FreeLibrary(lib);
    return 1;
  }
  return 0;
}
/* adapter (102) and mode (103) selection; the choice is stored as "d8_Guid" / "d8_Mode" */
BOOL CALLBACK d8_DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
  char str[0x100];
  char buf[0x200];
  UINT m;
  int i, idx;
  HKEY cfg;
  GUID *guid;
  D3DDISPLAYMODE *mode;
  char *s;

  switch (msg) {
  case WM_COMMAND:
    switch (LOWORD(wp)) {
    case IDOK:
      PostMessage(dlg, WM_CLOSE, 0, 0);
      return 1;
    case 102:
      i = SendMessage(d8_AdapterCombo, CB_GETCURSEL, 0, 0);
      if (i == d8_LastAdapter)
        return 1;
      d8_LastAdapter = i;
      SendMessage(d8_ModeCombo, CB_RESETCONTENT, 0, 0);
      for (m = 0; m < d8_Adapters[i].nModes; m++) {
        sprintf(buf, "%i x %i x %i (%s)", d8_Adapters[i].modes[m].Width, d8_Adapters[i].modes[m].Height,
                d8_FormatBits(d8_Adapters[i].modes[m].Format), d8_FormatName(d8_Adapters[i].modes[m].Format));
        idx = SendMessage(d8_ModeCombo, CB_ADDSTRING, 0, (LPARAM)buf);
        SendMessage(d8_ModeCombo, CB_SETITEMDATA, idx, (LPARAM)&d8_Adapters[i].modes[m]);
      }
      SendMessage(d8_ModeCombo, CB_SETCURSEL, 0, 0);
      return 1;
    }
    break;
  case WM_INITDIALOG:
    d8_AdapterCombo = GetDlgItem(dlg, 102);
    d8_ModeCombo = GetDlgItem(dlg, 103);
    SetWindowText(dlg, txt_Ptrs[TXT_MAILAND + 154]);
    SetDlgItemText(dlg, 104, txt_Ptrs[TXT_MAILAND + 155]);
    SetDlgItemText(dlg, 105, txt_Ptrs[TXT_MAILAND + 157]);
    while (ShowCursor(TRUE) < 1)
      ;
    SendMessage(d8_AdapterCombo, CB_RESETCONTENT, 0, 0);
    for (m = 0; m < d8_NumAdapters; m++) {
      sprintf(buf, "%s (%s %i.%i.%i.%i)", d8_Adapters[m].id.Description, d8_Adapters[m].id.Driver,
              HIWORD(d8_Adapters[m].id.DriverVersion.HighPart), LOWORD(d8_Adapters[m].id.DriverVersion.HighPart),
              HIWORD(d8_Adapters[m].id.DriverVersion.LowPart), LOWORD(d8_Adapters[m].id.DriverVersion.LowPart));
      idx = SendMessage(d8_AdapterCombo, CB_ADDSTRING, 0, (LPARAM)buf);
      SendMessage(d8_AdapterCombo, CB_SETITEMDATA, idx, (LPARAM)&d8_Adapters[m].id.DeviceIdentifier);
    }
    SendMessage(d8_AdapterCombo, CB_SETCURSEL, 0, 0);
    if (d8_ModeByCaller) {
      EnableWindow(d8_ModeCombo, FALSE);
      if (d8_NumAdapters <= 1)
        PostMessage(dlg, WM_CLOSE, 0, 0);
    }
    BringWindowToTop(dlg);
    return 1;
  case WM_CLOSE:
    cfg = reg_OpenKey("d8_vesa", 2);
    if (cfg) {
      i = SendMessage(d8_AdapterCombo, CB_GETCURSEL, 0, 0);
      if (i >= 0) {
        guid = (GUID *)SendMessage(d8_AdapterCombo, CB_GETITEMDATA, i, 0);
        if (guid && (s = dd_GuidToString(guid, str)) != NULL)
          reg_SetString(cfg, "d8_Guid", s);
      }
      i = SendMessage(d8_ModeCombo, CB_GETCURSEL, 0, 0);
      if (i >= 0) {
        mode = (D3DDISPLAYMODE *)SendMessage(d8_ModeCombo, CB_GETITEMDATA, i, 0);
        if (mode && (s = d8_ModeToString(mode, str)) != NULL)
          reg_SetString(cfg, "d8_Mode", s);
      }
      reg_CloseKey(cfg);
    }
    while (ShowCursor(FALSE) > 0)
      ;
    EndDialog(dlg, 0);
    return 1;
  }
  return 0;
}
/* the name of a display format (NULL if unknown) */
char *d8_FormatName(D3DFORMAT fmt) {
  if (fmt >= D3DFMT_R8G8B8 && fmt <= D3DFMT_A2B10G10R10)
    return (char *)d8_FormatNames[fmt - D3DFMT_R8G8B8];
  return NULL;
}
/* for the "d8_Guid" setting */
char *dd_GuidToString(GUID *guid, char *s) {
  char *ret = NULL;

  if (guid && s) {
    sprintf(s, "%08x-%04x-%04x-%02x%02x%02x%02x%02x%02x%02x%02x", guid->Data1, guid->Data2, guid->Data3,
            guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3], guid->Data4[4], guid->Data4[5],
            guid->Data4[6], guid->Data4[7]);
    ret = s;
  }
  return ret;
}
/* for the "d8_Mode" setting: width x height x format x depth format */
char *d8_ModeToString(D3DDISPLAYMODE *mode, char *s) {
  char *ret = NULL;

  if (mode && s) {
    sprintf(s, "%ux%ux%ux%u", mode->Width, mode->Height, mode->Format, mode->RefreshRate);
    ret = s;
  }
  return ret;
}
/* reads "d8_Guid" / "d8_Mode": the adapter's index (-1 if none matches) and its mode; 1 if both */
char d8_LoadSettings(int *adapter, D3DDISPLAYMODE *mode) {
  HKEY cfg;
  GUID g;
  char buf[0x100];
  UINT i;
  char found = 0;

  mode->Width = 0;
  *adapter = -1;
  cfg = reg_OpenKey("d8_vesa", 1);
  if (cfg != (HKEY)-1) {
    if (reg_GetString(cfg, "d8_Guid", buf) && dd_StringToGuid(buf, &g)) {
      for (i = 0; i < d8_NumAdapters; i++) {
        if (!memcmp(&g, &d8_Adapters[i].id.DeviceIdentifier, sizeof(GUID))) {
          *adapter = i;
          if (reg_GetString(cfg, "d8_Mode", buf) && d8_StringToMode(buf, mode))
            found = 1;
        }
      }
    }
    reg_CloseKey(cfg);
  }
  return found;
}
/* parses "xxxxxxxx-xxxx-xxxx-xxxxxxxxxxxxxxxx" into guid: 1 if all eleven fields were read */
char dd_StringToGuid(char *s, GUID *guid) {
  int d1, d2, d3;
  int b0, b1, b2, b3, b4, b5, b6, b7;
  char ok = 0;

  if (s && *s && guid) {
    ok = sscanf(s, "%08x-%04x-%04x-%02x%02x%02x%02x%02x%02x%02x%02x", &d1, &d2, &d3, &b0, &b1, &b2, &b3, &b4, &b5,
                &b6, &b7) == 11;
    guid->Data1 = d1;
    guid->Data2 = d2;
    guid->Data3 = d3;
    guid->Data4[0] = b0;
    guid->Data4[1] = b1;
    guid->Data4[2] = b2;
    guid->Data4[3] = b3;
    guid->Data4[4] = b4;
    guid->Data4[5] = b5;
    guid->Data4[6] = b6;
    guid->Data4[7] = b7;
  }
  return ok;
}
/* parses a "d8_Mode" setting */
char d8_StringToMode(char *s, D3DDISPLAYMODE *mode) {
  char ok = 0;

  if (s && *s && mode) {
    mode->RefreshRate = 0;
    ok = sscanf(s, "%ux%ux%ux%u", &mode->Width, &mode->Height, &mode->Format, &mode->RefreshRate) == 4;
  }
  return ok;
}
/* releases the font, the device and Direct3D */
void dd_Exit(void) {
  d8_InvalidateObjects();
  dd_FreeImage();
  if (d8_Font) {
    d8_RefCount = d8_Font->lpVtbl->Release(d8_Font);
    d8_Font = NULL;
  }
  if (d8_Device) {
    d8_RefCount = d8_Device->lpVtbl->Release(d8_Device);
    d8_Device = NULL;
  }
  if (d8_D3D) {
    d8_RefCount = d8_D3D->lpVtbl->Release(d8_D3D);
    d8_D3D = NULL;
  }
}
/* starts collecting lines: locks the line vertex buffer */
void dd_BeginLines(void) {
  if (dd_NumLineVerts != -1)
    err_Message("Missing dd_EndLines!");
  dd_NumLineVerts = 0;
  dd_LineBuffer->lpVtbl->Lock(dd_LineBuffer, 0, 0, (BYTE **)&dd_LineVerts, D3DLOCK_DISCARD);
}
/* adds a screen space line */
void dd_Line(int x0, int y0, int x1, int y1, DWORD color) {
  if (dd_NumLineVerts == -1)
    err_Message("dd_Line called w/o dd_BeginLines!");
  if (dd_NumLineVerts < dd_MAX_LINES * 2) {
    dd_LineVerts[dd_NumLineVerts].x = (float)x0;
    dd_LineVerts[dd_NumLineVerts].y = (float)y0;
    dd_LineVerts[dd_NumLineVerts].z = 0.0f;
    dd_LineVerts[dd_NumLineVerts].rhw = 1.0f;
    dd_LineVerts[dd_NumLineVerts].color = color;
    dd_NumLineVerts++;
    dd_LineVerts[dd_NumLineVerts].x = (float)x1;
    dd_LineVerts[dd_NumLineVerts].y = (float)y1;
    dd_LineVerts[dd_NumLineVerts].z = 0.0f;
    dd_LineVerts[dd_NumLineVerts].rhw = 1.0f;
    dd_LineVerts[dd_NumLineVerts].color = color;
    dd_NumLineVerts++;
  } else
    err_Message("Too many lines in dd_Line(): Increase dd_MAX_LINES in d8_vesa.c!");
}
/* draws the collected lines */
void dd_EndLines(void) {
  if (dd_NumLineVerts == -1)
    err_Message("dd_EndLines called w/o dd_BeginLines!");
  if (dd_NumLineVerts >= 0) {
    dd_LineBuffer->lpVtbl->Unlock(dd_LineBuffer);
    if (dd_NumLineVerts > 0 && d8_Device->lpVtbl->BeginScene(d8_Device) >= 0) {
      d8_Device->lpVtbl->SetVertexShader(d8_Device, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
      d8_Device->lpVtbl->SetStreamSource(d8_Device, 0, dd_LineBuffer, sizeof(D8LINEVERTEX));
      d8_Device->lpVtbl->SetRenderState(d8_Device, D3DRS_ZENABLE, FALSE);
      d8_Device->lpVtbl->DrawPrimitive(d8_Device, D3DPT_LINELIST, 0, dd_NumLineVerts / 2);
      d8_Device->lpVtbl->EndScene(d8_Device);
    }
  }
  dd_NumLineVerts = -1;
}
/* before a Reset: the objects of the default pool go */
void d8_InvalidateObjects(void) {
  if (d8_Font)
    d8_Font->lpVtbl->OnLostDevice(d8_Font);
  if (dd_LineBuffer) {
    d8_RefCount = dd_LineBuffer->lpVtbl->Release(dd_LineBuffer);
    dd_LineBuffer = NULL;
  }
  d8_FreeScaler();
  d8_ScalerFailed = 0; /* a new device state: the scaling tried again */
}
/* resets the device with d8_PresParams; 1 on success */
char d8_Reset(void) {
  HRESULT hr = E_FAIL;

  if (d8_Device)
    hr = d8_Device->lpVtbl->Reset(d8_Device, &d8_PresParams);
  return hr == D3D_OK;
}
/* sets the gamma ramp's offset, gain and gamma of each channel */
void d8_SetGamma(float *offset, float *gain, float *gamma) {
  int i;

  for (i = 0; i < 3; i++) {
    d8_GammaOffset[i] = offset[i];
    d8_GammaGain[i] = gain[i];
    d8_Gamma[i] = gamma[i];
  }
  d8_ApplyGamma();
}
/* the gamma ramp from d8_GammaOffset / d8_GammaGain / d8_Gamma */
void d8_ApplyGamma(void) {
  D3DGAMMARAMP ramp;
  double e0, e1, e2;
  float f;
  int i;

  e0 = 1.0 / d8_Gamma[0];
  e1 = 1.0 / d8_Gamma[1];
  e2 = 1.0 / d8_Gamma[2];
  for (i = 0; i < 256; i++) {
    f = i * (1.0f / 255.0f);
    ramp.blue[i] = (WORD)(__min(1.0, __max(0.0, pow(d8_GammaGain[0] * f, e2) + d8_GammaOffset[0])) * 65535.0);
    ramp.green[i] = (WORD)(__min(1.0, __max(0.0, pow(d8_GammaGain[1] * f, e1) + d8_GammaOffset[1])) * 65535.0);
    ramp.red[i] = (WORD)(__min(1.0, __max(0.0, pow(d8_GammaGain[2] * f, e0) + d8_GammaOffset[2])) * 65535.0);
  }
  d8_Device->lpVtbl->SetGammaRamp(d8_Device, 0, &ramp);
}
/* after a Reset or the creation: the font, the line vertex buffer, the gamma ramp */
void d8_RestoreObjects(void) {
  if (!d8_Font)
    D3DXCreateFont(d8_Device, (HFONT)GetStockObject(ANSI_VAR_FONT), &d8_Font);
  if (d8_Font)
    d8_Font->lpVtbl->OnResetDevice(d8_Font);
  d8_Device->lpVtbl->CreateVertexBuffer(d8_Device, dd_MAX_LINES * 2 * sizeof(D8LINEVERTEX),
                                        D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, D3DFVF_XYZRHW | D3DFVF_DIFFUSE,
                                        D3DPOOL_DEFAULT, &dd_LineBuffer);
  d8_ApplyGamma();
}
/* the device's TestCooperativeLevel (E_FAIL without a device) */
HRESULT d8_TestCooperativeLevel(void) {
  HRESULT hr = E_FAIL;

  if (d8_Device)
    hr = d8_Device->lpVtbl->TestCooperativeLevel(d8_Device);
  return hr;
}
/* packs r/g/b into the display format (-1 if it is none of the four) */
DWORD dd_RGB(unsigned char r, unsigned char g, unsigned char b) {
  DWORD c = 0xffffffff;

  if (d8_DisplayMode.Format == D3DFMT_R5G6B5)
    c = (r >> 3 << 11) | (g >> 2 << 5) | (b >> 3);
  else if (d8_DisplayMode.Format == D3DFMT_X1R5G5B5)
    c = (r >> 3 << 10) | (g >> 3 << 5) | (b >> 3);
  else if (d8_DisplayMode.Format == D3DFMT_A8R8G8B8)
    c = (b << 24) | (g << 16) | (r << 8) | 0xff;
  else if (d8_DisplayMode.Format == D3DFMT_X8R8G8B8)
    c = (b << 24) | (g << 16) | (r << 8);
  return c;
}
/* splits the packed color c of the display format into r / g / b */
void dd_SplitRGB(DWORD c, unsigned char *r, unsigned char *g, unsigned char *b) {
  if (d8_DisplayMode.Format == D3DFMT_R5G6B5) {
    *r = (unsigned char)(((c >> 11) & 0x1f) << 3);
    *g = (unsigned char)(((c >> 5) & 0x3f) << 2);
    *b = (unsigned char)((c & 0x1f) << 3);
  } else if (d8_DisplayMode.Format == D3DFMT_X1R5G5B5) {
    *r = (unsigned char)(((c >> 10) & 0x1f) << 3);
    *g = (unsigned char)(((c >> 5) & 0x1f) << 3);
    *b = (unsigned char)((c & 0x1f) << 3);
  } else if (d8_DisplayMode.Format == D3DFMT_A8R8G8B8 || d8_DisplayMode.Format == D3DFMT_X8R8G8B8) {
    *b = (unsigned char)(c >> 24);
    *g = (unsigned char)(c >> 16);
    *r = (unsigned char)(c >> 8);
  }
}
/* draws tex (tw x th) over the rectangle x, y, w, h of the render target with the filter f; the -0.5 puts texel
   centres on pixel centres */
static void d8_ScalerQuad(LPDIRECT3DTEXTURE8 tex, float x, float y, float w, float h, D3DTEXTUREFILTERTYPE f) {
  LPDIRECT3DDEVICE8 d = d8_Device;
  D8SCALERVERTEX v[4] = {{x - 0.5f, y - 0.5f, 0.0f, 1.0f, 0.0f, 0.0f},
                         {x + w - 0.5f, y - 0.5f, 0.0f, 1.0f, 1.0f, 0.0f},
                         {x - 0.5f, y + h - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f},
                         {x + w - 0.5f, y + h - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f}};

  d->lpVtbl->SetTexture(d, 0, (LPDIRECT3DBASETEXTURE8)tex);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_MINFILTER, f);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_MAGFILTER, f);
  d->lpVtbl->DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2, v, sizeof(D8SCALERVERTEX));
}

/* the states of the scaling's passes: a textured quad copied as it is (no depth, blending, fog or lighting) */
static void d8_ScalerStates(void) {
  LPDIRECT3DDEVICE8 d = d8_Device;

  d->lpVtbl->SetVertexShader(d, D3DFVF_XYZRHW | D3DFVF_TEX1);
  d->lpVtbl->SetPixelShader(d, 0);
  d->lpVtbl->SetRenderState(d, D3DRS_ZENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_ZWRITEENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_ALPHABLENDENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_ALPHATESTENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_STENCILENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_FOGENABLE, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_LIGHTING, FALSE);
  d->lpVtbl->SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE);
  d->lpVtbl->SetRenderState(d, D3DRS_FILLMODE, D3DFILL_SOLID);
  d->lpVtbl->SetRenderState(d, D3DRS_COLORWRITEENABLE, 0xf);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_TEXCOORDINDEX, 0);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
  d->lpVtbl->SetTextureStageState(d, 0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
  d->lpVtbl->SetTextureStageState(d, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  d->lpVtbl->SetTextureStageState(d, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  d->lpVtbl->SetTexture(d, 1, NULL);
}

/* (re)creates what the scaling needs for a frame of w x h scaled by m into a client area of cw x ch (src: the
   back buffer's copy too, not needed for dd_PresentImage's own texture); 0 if Direct3D refused something */
static int d8_ScalerPrepare(UINT w, UINT h, UINT m, UINT cw, UINT ch, int src) {
  LPDIRECT3DDEVICE8 d = d8_Device;
  D3DFORMAT fmt = d8_PresParams.BackBufferFormat;
  D3DPRESENT_PARAMETERS pp;

  if (d8_ScalerBlock == 0 && d->lpVtbl->CreateStateBlock(d, D3DSBT_ALL, &d8_ScalerBlock) != D3D_OK) {
    d8_ScalerBlock = 0;
    return 0;
  }
  if (src && (d8_ScalerSrc == NULL || d8_ScalerW != w || d8_ScalerH != h)) {
    if (d8_ScalerSrc)
      d8_ScalerSrc->lpVtbl->Release(d8_ScalerSrc);
    d8_ScalerSrc = NULL;
    if (d->lpVtbl->CreateTexture(d, w, h, 1, D3DUSAGE_RENDERTARGET, fmt, D3DPOOL_DEFAULT, &d8_ScalerSrc) != D3D_OK)
      return 0;
    d8_ScalerW = w;
    d8_ScalerH = h;
  }
  if (m > 1 && (d8_ScalerUp == NULL || d8_ScalerUpW != w * m || d8_ScalerUpH != h * m)) {
    if (d8_ScalerUp)
      d8_ScalerUp->lpVtbl->Release(d8_ScalerUp);
    d8_ScalerUp = NULL;
    if (d->lpVtbl->CreateTexture(d, w * m, h * m, 1, D3DUSAGE_RENDERTARGET, fmt, D3DPOOL_DEFAULT, &d8_ScalerUp) !=
        D3D_OK)
      return 0;
    d8_ScalerUpW = w * m;
    d8_ScalerUpH = h * m;
  }
  if (d8_ScalerChain == NULL || d8_ScalerCW != cw || d8_ScalerCH != ch) {
    if (d8_ScalerChain)
      d8_ScalerChain->lpVtbl->Release(d8_ScalerChain);
    d8_ScalerChain = NULL;
    memset(&pp, 0, sizeof pp);
    pp.BackBufferWidth = cw;
    pp.BackBufferHeight = ch;
    pp.BackBufferFormat = fmt;
    pp.BackBufferCount = 1;
    pp.SwapEffect = D3DSWAPEFFECT_COPY_VSYNC; /* the frame rate held at the display's (d8_CreateDevice) */
    pp.hDeviceWindow = d8_DevWindow;
    pp.Windowed = TRUE;
    if (d->lpVtbl->CreateAdditionalSwapChain(d, &pp, &d8_ScalerChain) != D3D_OK)
      return 0;
    d8_ScalerCW = cw;
    d8_ScalerCH = ch;
  }
  return 1;
}

/* the scaled frame presented through d8_ScalerChain: the w x h texture img (NULL: the back buffer, copied to
   d8_ScalerSrc), blown up with point sampling to the smallest whole multiple m that covers dst (d8_ScalerUp), and
   that drawn into dst with bilinear filtering. Each frame pixel so becomes an even block, blended only where a block
   edge falls inside a window pixel; a dst that is an exact multiple (or no larger than the frame) is a single pass.
   The game's states (a state block), render target and depth surface are put back after. 0 if any step failed
   (nothing presented). */
static int d8_PresentScaled(LPDIRECT3DTEXTURE8 img, UINT w, UINT h, const RECT *dst) {
  LPDIRECT3DDEVICE8 d = d8_Device;
  LPDIRECT3DSURFACE8 bb = NULL, rt = NULL, ds = NULL, s = NULL;
  LPDIRECT3DTEXTURE8 src;
  RECT c;
  UINT cw, ch, dw, dh, m, mh;
  POINT origin = {0, 0};
  int ok = 0, scene;

  GetClientRect(d8_DevWindow, &c);
  cw = (UINT)(c.right - c.left);
  ch = (UINT)(c.bottom - c.top);
  dw = (UINT)(dst->right - dst->left);
  dh = (UINT)(dst->bottom - dst->top);
  if (cw == 0 || ch == 0 || dw == 0 || dh == 0)
    return 1; /* minimised: nothing to show */
  m = (dw + w - 1) / w;
  mh = (dh + h - 1) / h;
  if (mh > m)
    m = mh;
  while (m > 1 && (w * m > d8_D3DCaps.MaxTextureWidth || h * m > d8_D3DCaps.MaxTextureHeight))
    m--;
  if (dw == w * m && dh == h * m)
    m = 1; /* an exact multiple: point sampling straight into dst */
  if (!d8_ScalerPrepare(w, h, m, cw, ch, img == NULL))
    return 0;

  d->lpVtbl->CaptureStateBlock(d, d8_ScalerBlock);
  d->lpVtbl->GetRenderTarget(d, &rt);
  if (d->lpVtbl->GetDepthStencilSurface(d, &ds) != D3D_OK)
    ds = NULL;
  if (img == NULL) {
    if (d->lpVtbl->GetBackBuffer(d, 0, D3DBACKBUFFER_TYPE_MONO, &bb) != D3D_OK)
      goto done;
    d8_ScalerSrc->lpVtbl->GetSurfaceLevel(d8_ScalerSrc, 0, &s);
    if (s == NULL || d->lpVtbl->CopyRects(d, bb, NULL, 0, s, &origin) != D3D_OK)
      goto done;
    s->lpVtbl->Release(s);
    s = NULL;
    src = d8_ScalerSrc;
  } else
    src = img;

  scene = d->lpVtbl->BeginScene(d) == D3D_OK; /* already in one when it fails */
  d8_ScalerStates();

  if (m > 1) { /* the point-sampled blow-up */
    d8_ScalerUp->lpVtbl->GetSurfaceLevel(d8_ScalerUp, 0, &s);
    if (s == NULL || d->lpVtbl->SetRenderTarget(d, s, NULL) != D3D_OK)
      goto end_scene;
    d8_ScalerQuad(src, 0.0f, 0.0f, (float)(w * m), (float)(h * m), D3DTEXF_POINT);
    s->lpVtbl->Release(s);
    s = NULL;
  }
  d8_ScalerChain->lpVtbl->GetBackBuffer(d8_ScalerChain, 0, D3DBACKBUFFER_TYPE_MONO, &s);
  if (s == NULL || d->lpVtbl->SetRenderTarget(d, s, NULL) != D3D_OK)
    goto end_scene;
  d->lpVtbl->Clear(d, 0, NULL, D3DCLEAR_TARGET, 0xff000000, 1.0f, 0); /* the bars */
  if (m > 1)
    d8_ScalerQuad(d8_ScalerUp, (float)dst->left, (float)dst->top, (float)dw, (float)dh, D3DTEXF_LINEAR);
  else
    d8_ScalerQuad(src, (float)dst->left, (float)dst->top, (float)dw, (float)dh,
                  dw >= w && dw % w == 0 && dh % h == 0 ? D3DTEXF_POINT : D3DTEXF_LINEAR);
  ok = 1;
end_scene:
  d->lpVtbl->SetTexture(d, 0, NULL);
  if (scene)
    d->lpVtbl->EndScene(d);
done:
  if (s)
    s->lpVtbl->Release(s);
  if (bb)
    bb->lpVtbl->Release(bb);
  if (rt) {
    d->lpVtbl->SetRenderTarget(d, rt, ds);
    rt->lpVtbl->Release(rt);
  }
  if (ds)
    ds->lpVtbl->Release(ds);
  d->lpVtbl->ApplyStateBlock(d, d8_ScalerBlock); /* after the render target: it also brings the viewport back */
  if (ok) {
    HRESULT hr = d8_ScalerChain->lpVtbl->Present(d8_ScalerChain, NULL, NULL, NULL, NULL);

    /* a lost device is the game's to handle (d8_TestCooperativeLevel, then a Reset), not a refusal */
    if (hr != D3D_OK && hr != D3DERR_DEVICELOST)
      ok = 0;
  }
  return ok;
}

/* presents the back buffer into the window's frame rectangle (sdl3_GetPresentRect: as large as it fits, bars
   around it): scaled sharply (d8_PresentScaled) or, when Direct3D refuses that, stretched by Present (driver
   filtered) from then on until the next Reset */
void dd_Flip(void) {
  RECT dst;

  sdl3_GetPresentRect(d8_PresParams.BackBufferWidth, d8_PresParams.BackBufferHeight, &dst);
  if (!d8_ScalerFailed) {
    if (d8_PresentScaled(NULL, d8_PresParams.BackBufferWidth, d8_PresParams.BackBufferHeight, &dst))
      return;
    d8_ScalerFailed = 1;
    d8_FreeScaler();
  }
  d8_Device->lpVtbl->Present(d8_Device, NULL, &dst, d8_DevWindow, NULL);
}

/* dd_PresentImage without the scaling (Direct3D refused it, d8_ScalerFailed): the image drawn bilinear into the
   back buffer, as large as it fits with its shape kept and black around it, and that presented as dd_Flip's
   fallback does. The back buffer keeps the image; the game draws its next frame over all of it */
static int d8_PresentImageStretched(void) {
  LPDIRECT3DDEVICE8 d = d8_Device;
  LPDIRECT3DSURFACE8 bb = NULL, rt = NULL, ds = NULL;
  DWORD block = 0;
  UINT bw = d8_PresParams.BackBufferWidth, bh = d8_PresParams.BackBufferHeight, iw = d8_ImageW, ih = d8_ImageH;
  float x, y, w, h;
  RECT dst;
  int ok = 0, scene;

  if ((unsigned long long)bw * ih > (unsigned long long)bh * iw) { /* full height, bars left and right */
    h = (float)bh;
    w = (float)((unsigned long long)iw * bh / ih);
  } else {
    w = (float)bw;
    h = (float)((unsigned long long)ih * bw / iw);
  }
  x = (float)(UINT)(((float)bw - w) / 2.0f);
  y = (float)(UINT)(((float)bh - h) / 2.0f);

  if (d->lpVtbl->CreateStateBlock(d, D3DSBT_ALL, &block) != D3D_OK)
    return 0;
  d->lpVtbl->GetRenderTarget(d, &rt);
  if (d->lpVtbl->GetDepthStencilSurface(d, &ds) != D3D_OK)
    ds = NULL;
  if (d->lpVtbl->GetBackBuffer(d, 0, D3DBACKBUFFER_TYPE_MONO, &bb) != D3D_OK ||
      d->lpVtbl->SetRenderTarget(d, bb, NULL) != D3D_OK)
    goto done;
  scene = d->lpVtbl->BeginScene(d) == D3D_OK;
  d8_ScalerStates();
  d->lpVtbl->Clear(d, 0, NULL, D3DCLEAR_TARGET, 0xff000000, 1.0f, 0);
  d8_ScalerQuad(d8_Image, x, y, w, h, D3DTEXF_LINEAR);
  d->lpVtbl->SetTexture(d, 0, NULL);
  if (scene)
    d->lpVtbl->EndScene(d);
  ok = 1;
done:
  if (bb)
    bb->lpVtbl->Release(bb);
  if (rt) {
    d->lpVtbl->SetRenderTarget(d, rt, ds);
    rt->lpVtbl->Release(rt);
  }
  if (ds)
    ds->lpVtbl->Release(ds);
  d->lpVtbl->ApplyStateBlock(d, block);
  d->lpVtbl->DeleteStateBlock(d, block);
  if (ok) {
    sdl3_GetPresentRect(bw, bh, &dst);
    d->lpVtbl->Present(d, NULL, &dst, d8_DevWindow, NULL);
  }
  return ok;
}

int dd_PresentImage(const void *bgrx, int w, int h, int pitch) {
  LPDIRECT3DDEVICE8 d = d8_Device;
  D3DLOCKED_RECT lr;
  RECT dst;
  int y;

  if (d == NULL || bgrx == NULL || w <= 0 || h <= 0)
    return 0;
  if (d8_Image == NULL || d8_ImageW != (UINT)w || d8_ImageH != (UINT)h) {
    dd_FreeImage();
    if (d->lpVtbl->CreateTexture(d, (UINT)w, (UINT)h, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &d8_Image) != D3D_OK) {
      d8_Image = NULL;
      return 0;
    }
    d8_ImageW = (UINT)w;
    d8_ImageH = (UINT)h;
  }
  if (d8_Image->lpVtbl->LockRect(d8_Image, 0, &lr, NULL, 0) != D3D_OK)
    return 0;
  for (y = 0; y < h; y++)
    memcpy((unsigned char *)lr.pBits + (size_t)y * lr.Pitch, (const unsigned char *)bgrx + (size_t)y * pitch,
           (size_t)w * 4);
  d8_Image->lpVtbl->UnlockRect(d8_Image, 0);

  if (!d8_ScalerFailed) {
    sdl3_GetPresentRect(w, h, &dst);
    if (d8_PresentScaled(d8_Image, (UINT)w, (UINT)h, &dst))
      return 1;
    d8_ScalerFailed = 1;
    d8_FreeScaler();
  }
  return d8_PresentImageStretched();
}

void dd_FreeImage(void) {
  if (d8_Image)
    d8_Image->lpVtbl->Release(d8_Image);
  d8_Image = NULL;
  d8_ImageW = 0;
  d8_ImageH = 0;
}
