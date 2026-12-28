/* main.c -- Program level code: the main window, engine start and stop, the main menu, network and character creation
   dialogs, the round loop. */
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "main.h"
#include "he.h"
#include "sfx.h"
#include <objbase.h>
#include "f3gm.h"
#include "mov.h"
#include "txt.h"
#include "di_input.h"
#include "evt.h"
#include <d3d.h>
#include "d3.h"
#include "d3_light.h"
#include "d3_engine.h"
#include "data_views.h"
#include "d2.h"
#include "lc.h"
#include "ecmd.h"
#include "ts_texture.h"
#include "menu.h"
#include "ai.h"
#include "gfx.h"
#include "dd_vesa.h"
#include "d3_interface.h"
#include "d3_int_io.h"
#include "err.h"
#include "tr.h"
#include "simrng.h" /* the port's weather seed */
#include "vfs.h"
#include "tb.h"
#include "msx.h"
#include "evtc.h"
#include "sndc.h"
#include "net.h"
#include "f3gm_carry.h" /* GMCARRYREC, gm_CarryRecs */
#include "ls.h"  /* ls_SavePath (LSSAVE, its NETHDR), the save game functions */
#include "udp.h" /* udp_FindServers, UDPSERVER */
#define GAPDATA __declspec(align(1)) unsigned char

void main_Nothing(
    void); /* unlinked, defined at the end of the unit (an empty body above its callers would let VC6 drop the calls) */

/* full rebuild: the symbols whose original addresses the code above spells literally */
extern int main_Inactive; /* 0x6f2584, 1 while the app is deactivated */
/* clang-format off */
extern unsigned char ai_GfxResolution;  /* 0x6f2f94 (menu.c: OPTIONBYTES): @original main_OpenScreen reads it as a byte object (0x531d43 mov al, byte ptr [0x6f2f94]); through the 4-byte union VC6 loads the dword and masks it (.word & 0xff, and eax, 0xff) or, as .byte[0], keeps the stores in memory (mov byte [x], 1 where the original holds al): main_OpenScreen / WinMain fall to draft */
/* clang-format on */
extern int ai_ScreenModeH;
extern int ai_ScreenModeW;
extern struct SCREENMODE {
  int w, h;
} ai_ScreenModes[];
extern int di_MaxX;
extern char main_GamePath[];
extern int main_TextureDivider;
#include "cm_types.h"
extern GAPDATA full_data_5f320c[];
extern int main_TextReopen;
extern int main_HmtMode;
extern int main_HmtBuild;
extern char main_AppDir[];
#include "f3init_types.h"
extern GAPDATA full_data_5f1084[];
extern char ai_OptionsFileArray[288];

extern GAPDATA full_data_602568[];

extern unsigned char hst_TextsOn;
extern int ai_Rivals[7];

extern float gm_DayStartHours[],
    gm_DayEndHours[];                        /* 0x617830 / 0x617840 (f3gm.c) */
extern struct SBBANK *main_SoundBanksArray[0x80]; /* 0x75df20 */
extern char cm_RequestedSaveName[0x40];
extern int main_LastLoadProgress;     /* 0x6f2610 */
extern struct D3BGF *main_BookObject; /* 0x6f2614 */
extern float gm_DayStartHours[],
    gm_DayEndHours[]; /* 0x617830 / 0x617840 (f3gm.c) */
extern int
    main_NoRoundFade; /* 0x6f25c0, 1 skips the black fade before the round page */
extern unsigned char
    main_GameEnded; /* 0x6f25ad, sv.c: nonzero when the player reached the game's goal */
extern struct SBBANK *main_BankWind; /* 0x75e630, the wind sound bank */

extern int ai_NextCharNumber;
extern AIJOB he_Evts
    [0x400]; /* 0x6fab40, the 0x400 event records (ls.h cannot see AIJOB) */
extern GAPDATA full_data_6024e4[];

extern char main_MoviePath[0x104]; /* 0x624798, the movie directory */
extern int main_Movie;             /* 0x6f241c, the playing movie's id */
extern int di_Disabled;
/* clang-format off */
extern unsigned char ai_GfxResolution;  /* 0x6f2f94 (menu.c: OPTIONBYTES): @original main_OpenScreen reads it as a byte object (0x531d43 mov al, byte ptr [0x6f2f94]); through the 4-byte union VC6 loads the dword and masks it (.word & 0xff, and eax, 0xff) or, as .byte[0], keeps the stores in memory (mov byte [x], 1 where the original holds al): main_OpenScreen / WinMain fall to draft */
/* clang-format on */
extern struct SCREENMODE ai_ScreenModes[];

extern unsigned char main_GfxPath[];
extern char main_OwnDir[MAX_PATH];

void main_EndGame(void);
void main_CloseLoadingScreen(void);
void main_RundenBeginn(void);
void main_EndRound(void);
void main_RoundReport(void);

void main_SettleRound(unsigned short pl);
void main_PlayOutro(void);

extern unsigned int d3anim_CacheMax; /* 0x5f927c, d3_anim.h */
void ai_ClearTurnTable(
    void); /* 0x587de0, sv_t.c: not in sv_t.h (adding it there moves sv_t's drafts ai_TutorialInitChapter3 / ai_TutorialInitChapter5) */
int main_PreloadSound(char *f); /* 0x537c70 */
int main_ChooseCity(
    int unused,
    int host); /* 0x537230, the player setup / city choice of a new game ("Menu\CHOOSECITY", the start menu page "Startmenu/A_Stadtwahl.esc"; host = 1 for a network host (the list of ".NET" files, else ".CTY"): lists the city files
"gamedata/cities/*" (0x5d33b0: up to 64 records of 0x210 bytes, the path at +0x109), reads each header (0x51cee0, an LSHDR: +5 the name, from which the city point is created (ai_CreateCityPoint, its dummy "dummy_<NAME>"), +0x30 slotByte the player limit; diff[i] = limit - players (0x62489c)),
creates the name object of the city (0x59a2c0 "stadt_<name>", the text plate 0x52e1c0 from the table 0x143a1c0 by the key "_STADTAUSWAHL_<NAME>_INFO+0" (0x42e770)), puts the city tower "sp_STADTTURM" (0x446e10,
"sonstiges\wimpel_STADTTURM.baf") over the picked city (the pick object 0x448630 with a name starting with "stadt_" selects: sel; the default is the object of the 5th city) and shows its description
("_STADTAUSWAHL_<NAME>_BESCHR+0"); the buttons: ok (or enter / 0x1c) goes on to main_ChooseDifficulty and main_ChooseHistory (host: ends at once), the second button opens the opponent
selection main_ChooseOpponents (diff of the picked city); returns 1 when a game was set up (the second parameter is the host flag, the first unused) */
struct D3OBJECT;
void main_FreeSoundBanks(void); /* 0x537db0 */

#include "f3init.h"
#include "sv.h"
#include "sv_quickjump.h" /* SVQUICKJUMP: sv_QuickJump.panelFlag */
#include "mem.h"
#include "d3_d3d.h"
#include "io_text.h"
#include "d3_snd.h"
#include "d3_sky.h"
#include "d3_io_t.h"
#include "anm.h"
#include "d3_tools.h"
#include "ahm.h"
#include "gv.h"
#include "cm.h"
#include "amt.h"
#include "d3_anim.h"
#include "d3_io_a.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "f3snd.h"
#include "sblib.h"
#include "d3_pose.h"
#include "sv_t.h"
#include "lobby.h"
#include "am.h"
#include "ch.h"
#include "chc.h"
#include "hmt.h"
#include "hst.h"
#include "mission.h"
#include "rmsg.h"
#include "d3_fl.h"
#include "rt.h"   /* d2_OpenForm, d2_SetObjValue, d2_RadioAdd ..: the form calls of the round report and the dialogs */
#include "sdl3_platform.h" /* the window and its event loop */
#include "netsum.h" /* the port's checksum log: its command line flags */
#include "aishared.h" /* the port's AI counts */
#include "netrec.h" /* the port's record and replay */
#include "rng.h"    /* rng_PresRand */
#include "testplay.h" /* the port's scripted test player */
#include "srv.h"      /* the port's server, linked in */
#include "lnk.h"      /* the port's join by address: lnk_ParseAddress, lnk_Query */
#include "assets.h"   /* the port's patched archives */
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
#define ai_NumPlayersW (*(int *)&ai_NumPlayers)  /* 0x62489c, ai_NumPlayers as the dword around it: @original main_ChooseCity reads the count as mov ecx,[0x62489c]; and ecx,0xff (0x537319), main_PlayerCountDialog the same after its clamp (0x53281b) */
#define ai_CityName (ai_aDataPathname + 0x220)  /* 0x75dec0, the name of the chosen city (0x40 bytes inside ai_aDataPathname's block: game.INI [General] Stadt, main_ChooseCity) */
/* clang-format on */
/* unlinked, removed by /OPT:REF: IAT order (three USER32 and three GDI32 imports pulled after mov's ShowWindow and
   dd_vesa's CreateCompatibleDC, before this unit's UnregisterClassA and GetStockObject; notes/vc6-data.md, s28).
   Which six imports and the body are ours: paints text into the window's update region. The six parameters
   are part of main_RoundReport's tie-break (s21): with two to five it is 2 bytes off; its size class (raw 160..192)
   belongs to the /OPT:ICF survivor fit (s29). The TL's form paints no text: the TL image's hint/name strings
   (.idata$6, LINK's pull order) put SetTextColor and SetBkMode after LIBCMT's imports, pulled by D3DX8's font code,
   not in the game's GDI32 batch after GetStockObject, so no game object of the TL names them; and its Rich header
   counts one import member fewer (Import0 x224) than this function with TextOutA gives (x225) */
void main_PaintWindow(HWND wnd, int x, int y, char *text, int len, COLORREF col) {
  PAINTSTRUCT ps;

  if (wnd == 0 || text == 0)
    return;
  if (len < 0)
    len = strlen(text);
  BeginPaint(wnd, &ps);
  FillRect(ps.hdc, &ps.rcPaint, (HBRUSH)(COLOR_WINDOW + 1));
#ifndef REGUILD_TARGET_tl
  SetBkMode(ps.hdc, TRANSPARENT);
  SetTextColor(ps.hdc, col);
  TextOutA(ps.hdc, x, y, text, len);
#endif
  EndPaint(wnd, &ps);
}
/* 0x531670, destroys the game window (sdl3_DestroyWindow) */

void main_DestroyWindow(void) {
  sdl3_DestroyWindow();
}
/* 0x531690, shuts the screen / render side down: closes the video mode flag, marks the d2 layer active, frees the item
   list surfaces, saves the options, exits the 2D layer, deselects the scene, frees the snow mipmaps and shuts the 3D
   engine down, then releases the direct input devices */

void main_ShutdownScreen(void) {
  main_ScreenOpen = 0;
  d2_CutsceneActive = 1;
  d2_FreeItemListSurfaces();
  ai_SaveOptions();
  d2_Exit();
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  d3t_FreeSnowMipmaps();
  d3_Shutdown();
#ifdef REGUILD_TARGET_tl /* tl:0x51fa66: the TL closes the display here (d8_vesa) */
  dd_Exit();
#endif
  di_Exit();
}
/* 0x5316d0, shuts the game modules down in reverse order of their start (0x520f10 unregisters the tick callback of the sv screens) */

void main_ShutdownModules(void) {
  ai_SaveOptions();
  gm_FreeIconNames();
  main_FreeSoundBanks();
  evt_Shutdown();
  sv_UnregisterTick();
  if (snd_SfxEnabled != 0) {
    sb_Exit();
    d3snd_Exit();
  }
  if (snd_MusicEnabled != 0)
    msx_Exit();
  if (snd_SfxEnabled != 0) {
    sfx_Shutdown();
    d3sndw_Exit();
  }
  he_SaveMessageFilter();
  txt_FreeFiles();
  gm_Free();
  ai_FreeSettings();
  ahm_FreePrototypes();
  hmt_Exit();
  gv_FreeEffectObjects();
  ch_Close();
  ai_ResetMessages();
}
/* 0x531750, the exit handler (registered with 0x4220b0 by 0x531ba0): module shutdown, window shutdown, engine shutdown, window class, and restores the screen saver setting (0x531b80 (1)) when it was switched off */

void main_Exit(void) {
  netsum_Trace("main: exits");
  srv_Stop(); /* the port's: a host's server, if a game did not end through main_EndGame */
  main_ShutdownModules();
  main_ShutdownScreen();
  main_ShutdownEngine();
  main_DestroyWindow();
  if (main_PlatformNT_dx7 == 0 && main_ScreenSaverOff != 0)
    main_SetScreenSaver(1);
}

/* 0x531780's WM_ACTIVATEAPP, called on the game window's focus gained / lost (sdl3_platform.c): on activation the
   screen is restored (after the flip waits) and input and sound are reacquired; on deactivation everything is
   released, the game paused and the window sent to the bottom of the z order. The surfaces are read from their
   globals at every use, like the original. */
#ifdef REGUILD_TARGET_tl
/* the TL's device reset path (d8_vesa.h, d3_engine.c, surface.c, shp.c: main.c includes neither d8_vesa.h nor
   shp.h; d2.h / d3_tools.h declare the screen surface's and the weather's) */
long d8_TestCooperativeLevel(void); /* tl:0x419740 (HRESULT) */
char d3_ResetDevice(void);          /* tl:0x434120 */
void d2_LostRenderTarget(void);     /* tl:0x469260 */
void d2_ResetRenderTarget(void);    /* tl:0x469270 */
int d2_ExitShapes(void);            /* tl:0x46b4a0 */
int d2_ResetShapes(void);           /* tl:0x46be40 */
void d2_HidePicture(void);          /* tl:0x45d790 */
/* tl:0x51fb20's WM_ACTIVATEAPP, the TL's, called on the game window's focus gained / lost: on activation a lost device (neither E_FAIL nor D3D_OK from
   TestCooperativeLevel) is waited for until it can be reset (D3DERR_DEVICENOTRESET, 250 ms steps), then everything
   in the default pool is released, the device reset (d3_ResetDevice) and the buffers made again.
   The port's: a network game is not paused when the window loses the focus. The time base (tb_Paused) also stops
   d3_Time, which paces the network (sv_RunFrame sends and receives only when d3_Time passes cm_nStepNextNet): a
   paused machine stopped talking to the server, whose sync barrier then held every other player too. A single
   player game pauses as before (but not a copy started for the network, main_NetStart); main_FocusPaused
   remembers that the focus paused it, so that the focus coming back does not end a pause the player or an event
   set. */
static int main_FocusPaused;

void main_ActivateApp(int active) {
  if (active != 0) {
    if (main_Inactive != 0) {
      if (main_ScreenOpen != 0) {
        if (d8_TestCooperativeLevel() != E_FAIL && d8_TestCooperativeLevel() != 0) {
          while (d8_TestCooperativeLevel() != (long)0x88760869) /* D3DERR_DEVICENOTRESET */
            Sleep(250);
          d3t_ReleaseWeatherBuffers();
          d2_LostScreenSurface();
          d2_LostRenderTarget();
          d2_ExitShapes();
          d3_ResetDevice();
          d2_ResetShapes();
          d2_ResetRenderTarget();
          d2_ResetScreenSurface();
          d3t_CreateWeatherBuffers();
        }
        if (main_FocusPaused != 0) {
          tb_Paused = 0;
          main_FocusPaused = 0;
        }
        sfx_ReacquireAll(main_Window, SDL3_MSG_SFX_REACQUIRE);
        di_AcquireMouse(1);
        di_AcquireKeyboard(1);
      }
      main_Inactive = 0;
    }
  } else if (main_Inactive != 1) {
    main_Inactive = 1;
    if (main_ScreenOpen != 0) {
      di_AcquireMouse(0);
      di_AcquireKeyboard(0);
      sfx_ReleaseAll();
      /* the port's: single player pauses on its in-process session too (GAME_SOLO), the menus without a connection
         as the original; AUTOPLAY runs on */
      if ((NET_OFFLINE() || GAME_SOLO()) && main_NetStart == 0 && tb_Paused == 0 && main_AutoPlay == 0) {
        tb_Paused = 1;
        main_FocusPaused = 1;
      }
    }
    /* SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE: the focus event comes after the switch to the other window, which
       activating the game window again would undo */
    SetWindowPos(main_Window, HWND_BOTTOM, 0, 0, 0, 0, 0x13);
  }
}
#endif

/* 0x531a00, the version string: the build date literal "Oct  1 2003" is split at the blanks (strtok) into up to three tokens and the month token is looked up in the month table (Jan .. Dec); the
   index is not used afterwards. Writes "Europa 1400 - Gold Edition - 2.06" to out. The original reserves 0x164 bytes of locals, the month index is dead (date is a 0x100 byte buffer, reasoned from the frame) */

void main_BuildVersionString(char *out) {
  char sep[2] = " ";
  char months[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char date[0x100];
  char tok[3][0x10];
  char *t;
  int n;
  int i;

  strcpy(date, "Oct  1 2003");
  t = strtok(date, sep);
  n = 0;
  while (t != 0) {
    strcpy(tok[n++], t);
    t = strtok(0, sep);
  }
  for (i = 0; i < 12; i++) {
    if (strcmp(tok[0], months[i]) == 0)
      break;
  }
#ifdef REGUILD_TARGET_tl
  sprintf(out, "Die Gilde - Gold Edition - 2.06"); /* tl:0x51fe85 */
#else
  sprintf(out, "Europa 1400 - Gold Edition - 2.06");
#endif
}
/* 0x531b50, creates the single instance mutex "Die Gilde" (the handle stored in *mutex); returns 1 when it already existed (ERROR_ALREADY_EXISTS), 0 when new, -1 on failure */

unsigned main_CreateMutex(void **mutex) {
  HANDLE h;

  h = CreateMutexA(0, 1, "Die Gilde");
  if (h != 0) {
    *mutex = h;
    return GetLastError() == 0xb7;
  }
  return 0xffffffff;
}
/* 0x531b80, switches the screen saver (SPI_SETSCREENSAVEACTIVE 0x11) on / off */

void main_SetScreenSaver(unsigned on) { SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, on, 0, SPIF_SENDWININICHANGE); }
#ifdef REGUILD_TARGET_tl
/* tl:0x51fef0 (TL only), whether the screen saver is on (SPI_GETSCREENSAVEACTIVE 0x10); main_OpenScreen keeps it in
   main_ScreenSaverOff and switches it off for the full screen. The name is ours */

int main_GetScreenSaver(void) {
  int on = 0;

  SystemParametersInfoA(0x10, 0, &on, 0);
  return on;
}
#endif
/* 0x531ba0, the first init: registers the exit handler (0x4220b0 (0x531750, 0x44ee40, the window, 0x10)), sets 0x4226a0 (48000) / 0x42ea90 (0x80), creates "<path>gamedata\Screenshots" and starts the
   project gfx path (0x431490) */

int main_Init(void) {
  char dir[260];
  char msg[MAX_PATH];

  /* the port's: the logs in its own folder, not the install's (main_OwnDir) */
  if (main_OwnDir[0] != 0) {
    strcpy(err_Dir, main_OwnDir);
    err_Dir[strlen(err_Dir) - 1] = 0;
  }
  err_Init(main_Exit, d3io_NoopCallback, main_Window, 0x10);
  mem_Init(48000);
  tr_startup(0x80);
  sprintf(dir, "%sgamedata\\Screenshots", (char *)main_GfxPath);
  CreateDirectoryA(dir, 0);
  if (main_BaseGfxPath[0] != 0) {
    /* the port's: its patched archives made from the install's (assets.h) */
    if (assets_Write((char *)main_GfxPath, main_BaseGfxPath, msg, sizeof(msg)) == 0) {
      snprintf(dir, sizeof(dir), "assets: %s\n", msg);
      err_Write(dir, ERR_LOG, 1);
    }
    vfs_InitBase((char *)main_GfxPath, main_BaseGfxPath, 0);
  } else
    vfs_Init((char *)main_GfxPath, 0);
  tb_Init(TB_TICK_MS, 0);
  return 1;
}
/* 0x531c20, the engine shutdown (the low level parts) */

void main_ShutdownEngine(void) {
  tb_Exit();
  vfs_Exit(1);
  tr_shutdown();
  mem_Exit();
  err_Exit();
  mov_Exit();
}

int sv_PumpMessages();
#ifdef REGUILD_TARGET_tl /* the screen mode that makes a full screen window: the TL's is 0 (main_CreateWindow tl:0x520966, main_OpenScreen tl:0x5201ba) */
#define MAIN_MODE_FULLSCREEN 0
#else
#define MAIN_MODE_FULLSCREEN 3
#endif
#ifdef REGUILD_TARGET_tl
/* d8_vesa.h's, not included: pick's n is an int here as main_PickMode's (d8_vesa.h: UINT), whose loop compares
   it signed */
typedef struct MAINMODE { /* <d3d8.h>'s D3DDISPLAYMODE */
  UINT Width, Height, RefreshRate;
  int Format;
} MAINMODE;
void d8_FreeAdapters(void);                                                       /* tl:0x417fe0 */
UINT d8_EnumAdapters(UINT w, UINT h, unsigned char windowed);                     /* tl:0x4180c0 */
char d8_CreateDevice(HWND wnd, int (*pick)(int n, MAINMODE *modes), unsigned char windowed,
                     unsigned char triple);                                       /* tl:0x4186b0 */
/* tl:0x51ffc0 (TL only), d8_CreateDevice's mode choice: of the n display modes, the first of the screen size
   (ai_ScreenModeW x ai_ScreenModeH) in the first of the 16 bit formats R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4 that
   has one, else the first of the size in any format (-1: none). The name is ours */

int main_PickMode(int n, MAINMODE *modes) {
  int fmts[5];
  int *f;
  int first, i;
  MAINMODE *m;

  first = -1;
  fmts[0] = 0x17;
  fmts[1] = 0x18;
  fmts[2] = 0x19;
  fmts[3] = 0x1a;
  fmts[4] = 0;
  f = fmts;
  do {
    for (i = 0, m = modes; i < n; i++, m++) {
      if (m->Width == (UINT)ai_ScreenModeW && m->Height == (UINT)ai_ScreenModeH) {
        if (first == -1)
          first = i;
        if (*f == m->Format)
          return i;
      }
    }
    f++;
  } while (*f != 0);
  return first;
}
#endif

/* 0x531c50, opens the 3D / 2D screen for the display mode m (3 and 4 = full screen windows, topmost): picks a supported resolution (0 = 800x600, 1 = 1024x768, 2 = 1152x864: the chosen one is
   kept when its mode exists, else the first of the others that does), sizes and centres the window on the work area, fills the video record (the DXT1 texture format 0x31545844, the screen size,
   the Gfx/TextureDivider key, the view scale 512 / (640 / width)) for d3_Init, starts the input, sets the directories ("animations/", "objects/",
   "groups/", "scripts/", "forms\\") and opens the 2D layer with "gilde_add_on_<language>.gfx"; returns 1 on success.
   @original w and h are only set when AdjustWindowRectEx succeeds; on its failure the original reads them unset (VC6 packed both into
   ex's stack slot, so the code loads the window exstyle twice there) */
#ifdef REGUILD_TARGET_tl
int main_GetScreenSaver(void);
/* the port's: main_OpenScreen's SetWindowPos; a MINIMIZED window gets the place for when it is restored instead, as
   SetWindowPos would move the minimised window itself and activate it (the focus taken from the user's window) */
static void main_PlaceWindow(int x, int y, int w, int h) {
  WINDOWPLACEMENT wp;

  if (main_Minimized == 0) {
    SetWindowPos(main_Window, 0, x, y, w, h, 0);
    return;
  }
  wp.length = sizeof(wp);
  if (!GetWindowPlacement(main_Window, &wp))
    return;
  SetRect(&wp.rcNormalPosition, x, y, x + w, y + h);
  wp.showCmd = SW_SHOWMINNOACTIVE;
  SetWindowPlacement(main_Window, &wp);
}
/* tl:0x520050, the TL's: no resolution check (dd_CheckModes); a window is sized to the mode (the full screen's keeps
   the display's size), the
   video record is the TL's (no triple, no hi-colour tables; the windowed flag where the exe's has d3d); the device is
   made by d8_EnumAdapters / d8_CreateDevice (the mode main_PickMode chooses; "D3D8.1 failed!" ends the program), and
   for the full screen the screen saver is switched off.
   The second fill's order is the image's store schedule (cfg.d3d first, shadowSize before texParam, zbpp last). */
int main_OpenScreen(int m) {
  char path[260];
  RECT work;
  D3INITCFG cfg;
  RECT rc;
  int w, h, x, y, ex, style;

  cfg.w = 0;
  cfg.h = 0;
  cfg.bpp = 0x10;
  cfg.mode = 1;
  cfg.d3d = 1;
  cfg.maxpolys = 0x4000;
  cfg.texcount = 0x1000;
  cfg.texParam = 8;
  cfg.zbpp = 0x18;
  cfg.texbpp = 0;
  cfg.flFlag = 0;
  cfg.flShift = 0;
  cfg.flArg = 0;
  cfg.texShift = 0;
  cfg.shadowSize = 0x20;
  cfg.viewW = 0.0f;
  cfg.viewH = 0.0f;
  cfg.viewX = 0.0f;
  cfg.viewY = 0.0f;
  cfg.zn = 4.0f;
  cfg.zf = 12000.0f;
  cfg.scale = 640.0f;
  w = 0;
  h = 0;
  ai_LoadOptions();
  sv_ViewRectLeft = 0;
  sv_ViewRectTop = 0;
  sv_ViewRectRight = ai_ScreenModeW - 0x6a;
  sv_ViewRectBottom = ai_ScreenModeH;
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
  x = work.right - work.left;
  y = work.bottom - work.top;
  rc.left = 0;
  rc.top = 0;
  rc.right = ai_ScreenModeW;
  rc.bottom = ai_ScreenModeH;
  ex = GetWindowLongA(main_Window, GWL_EXSTYLE);
  style = GetWindowLongA(main_Window, GWL_STYLE);
  if (AdjustWindowRectEx(&rc, style, 0, ex)) {
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
  }
  /* the full screen window keeps the display's size */
  if (m != MAIN_MODE_FULLSCREEN)
    main_PlaceWindow(abs(x - w) / 2, abs(y - h) / 2, w, h);
  sv_PumpMessages();
  cfg.w = ai_ScreenModeW;
  cfg.h = ai_ScreenModeH;
  cfg.viewW = (float)ai_ScreenModeW;
  cfg.viewH = (float)ai_ScreenModeH;
  cfg.d3d = m == 1;
  cfg.texShift = main_TextureDivider;
  cfg.bpp = 0x10;
  cfg.mode = 0;
  cfg.viewX = 0.0f;
  cfg.viewY = 0.0f;
  cfg.flFlag = 1;
  cfg.flShift = 0;
  cfg.flArg = 0;
  cfg.shadowSize = 0x20;
  cfg.texParam = 8;
  cfg.texbpp = 0x31545844;
  cfg.maxpolys = 64000;
  cfg.texcount = 0x1000;
  cfg.zbpp = 0x20;
  cfg.zn = 4.0f;
  cfg.zf = 12000.0f;
  d3io_Lod.all = 2;
  cfg.scale = (float)(512.0 / (640.0 / (double)cfg.w));
  /* the device is always windowed: the back buffer is the mode's size in the desktop's format, and dd_Flip scales
     it into the window, full screen with bars (sdl3_GetPresentRect) */
  d8_EnumAdapters(ai_ScreenModeW, ai_ScreenModeH, 1);
  /* one back buffer (triple 0): dd_Flip's rectangle needs a copied back buffer (D3DSWAPEFFECT_COPY_VSYNC) */
  if (d8_CreateDevice(main_Window, main_PickMode, 1, 0) == 0) {
    netsum_Trace("screen: no Direct3D device (%dx%d)", ai_ScreenModeW, ai_ScreenModeH);
    err_Message("D3D8.1 failed!");
    d8_FreeAdapters();
    mem_Exit();
    err_Exit();
    return 0;
  }
  d8_FreeAdapters();
  if (d3_Init(&cfg, main_Window, (int)main_pInstance) == 0) {
    netsum_Trace("screen: d3_Init fails");
    return 0;
  }
  d3if_CreateCameras();
  while (ShowCursor(0) > 0)
    ;
  if (m == MAIN_MODE_FULLSCREEN) {
    if (main_PlatformNT_dx7 == 0) {
      main_ScreenSaverOff = main_GetScreenSaver();
      if (main_ScreenSaverOff != 0)
        main_SetScreenSaver(0);
    }
    di_Init(main_Window, main_pInstance, 1);
    di_SetMouseSpeed(80);
  } else
    di_Init(main_Window, main_pInstance, 6);
  ai_ApplyOptions();
  tex_SetPalette("textures/");
  strcpy(d3_AnimDir, "animations/");
  d3io_SetStockDir("objects/");
  strcpy(ai_aDataPathname, "groups/");
  strcpy(evt_Path, "scripts/");
  sprintf(d2_FormsDir, "forms\\");
  ai_ApplyGfxOptions();
  sprintf(path, "gilde_add_on_%s.gfx", txt_Language);
  if (d2_Open((int)main_Window, ai_ScreenModeW, ai_ScreenModeH, main_GamePath, path) == 0) {
    netsum_Trace("screen: d2_Open fails");
    return 0;
  }
  d2_MainWindow = (int)main_Window;
  di_MaxX = d2_ScreenWidth - 8;
  di_MaxY = d2_ScreenHVar;
  d2_CreateItemListSurfaces();
  sv_PumpMessages();
  return 1;
}
#else
int main_OpenScreen(int m) {
  char path[260];
  RECT work;
  D3INITCFG cfg;
  RECT rc;
  int w, h, x, y, ex, style, bad;

  cfg.w = 0;
  cfg.h = 0;
  cfg.bpp = 0x10;
  cfg.mode = 1;
  cfg.d3d = 1;
  cfg.triple = 0;
  cfg.maxpolys = 0x10000;
  cfg.texcount = 0x1000;
  cfg.maxhicol = 600;
  cfg.texParam = 8;
  cfg.zbpp = 0x10;
  cfg.texbpp = 0;
  cfg.flFlag = 0;
  cfg.flShift = 0;
  cfg.flArg = 0;
  cfg.texShift = 0x20;
  cfg.shadowSize = 0x284;
  cfg.viewW = 456.0f;
  cfg.viewH = 78.0f;
  cfg.viewX = 50.0f;
  cfg.viewY = 4.0f;
  cfg.zn = 12000.0f;
  cfg.zf = 512.0f;
  cfg.scale = 0.0f;
  ai_LoadOptions();
  if (dd_CheckModes(m, 0x10, main_Window, (int)main_pInstance) == 0)
    return 0;
  if (dd_Has800x600 == 0 && dd_Has1024x768 == 0 && dd_Has1152x864 == 0)
    return 0;
  bad = 0;
  if (ai_GfxResolution == 0 && dd_Has800x600 == 0)
    bad = 1;
  if (ai_GfxResolution == 1 && dd_Has1024x768 == 0)
    bad = 1;
  if (ai_GfxResolution == 2 && dd_Has1152x864 == 0)
    bad = 1;
  if (bad) {
    if (dd_Has800x600 != 0)
      ai_GfxResolution = 0;
    else if (dd_Has1024x768 != 0)
      ai_GfxResolution = 1;
    else if (dd_Has1152x864 != 0)
      ai_GfxResolution = 2;
    ai_ScreenModeW = ai_ScreenModes[ai_GfxResolution].w;
    ai_ScreenModeH = ai_ScreenModes[ai_GfxResolution].h;
  }
  sv_ViewRectLeft = 0;
  sv_ViewRectTop = 0;
  sv_ViewRectRight = ai_ScreenModeW - 0x6a;
  sv_ViewRectBottom = ai_ScreenModeH;
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
  x = work.right - work.left;
  y = work.bottom - work.top;
  rc.left = 0;
  rc.top = 0;
  rc.right = ai_ScreenModeW;
  rc.bottom = ai_ScreenModeH;
  ex = GetWindowLongA(main_Window, GWL_EXSTYLE);
  style = GetWindowLongA(main_Window, GWL_STYLE);
  if (AdjustWindowRectEx(&rc, style, 0, ex)) {
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
  }
  if (m == 3 || m == 4)
    SetWindowPos(main_Window, HWND_TOPMOST, abs(x - w) / 2, abs(y - h) / 2, w,
                 h, 0);
  else
    SetWindowPos(main_Window, 0, abs(x - w) / 2, abs(y - h) / 2, w, h, 0);
  sv_PumpMessages();
  cfg.w = ai_ScreenModeW;
  cfg.h = ai_ScreenModeH;
  cfg.viewW = (float)ai_ScreenModeW;
  cfg.viewH = (float)ai_ScreenModeH;
  cfg.shadowSize = 0x20;
  cfg.zbpp = 0x20;
  cfg.texShift = main_TextureDivider;
  cfg.bpp = 0x10;
  cfg.mode = m;
  cfg.d3d = 1;
  cfg.triple = 0;
  cfg.viewX = 0.0f;
  cfg.viewY = 0.0f;
  cfg.flFlag = 1;
  cfg.flShift = 0;
  cfg.flArg = 0;
  cfg.texParam = 4;
  cfg.texbpp = 0x31545844;
  cfg.maxpolys = 64000;
  cfg.texcount = 0x1000;
  cfg.maxhicol = 0;
  cfg.zn = 4.0f;
  cfg.zf = 12000.0f;
  d3io_Lod.all = 2;
  cfg.scale = (float)(512.0 / (640.0 / (double)cfg.w));
  d3_DefaultD3DConfig.shadows = 1;
  if (d3_Init(&cfg, main_Window, (int)main_pInstance) != 0) {
    d3if_CreateCameras();
    while (ShowCursor(0) > 0)
      ;
    if (cfg.mode == 3) {
      di_Init(main_Window, main_pInstance, 1);
      di_SetMouseSpeed(80);
    } else
      di_Init(main_Window, main_pInstance, 6);
    ai_ApplyOptions();
    tex_SetPalette("textures/");
    strcpy(d3_AnimDir, "animations/");
    d3io_SetStockDir("objects/");
    strcpy(ai_aDataPathname, "groups/");
    strcpy(evt_Path, "scripts/");
    sprintf(d2_FormsDir, "forms\\");
    ai_ApplyGfxOptions();
    sprintf(path, "gilde_add_on_%s.gfx", txt_Language);
    if (d2_Open((int)main_Window, ai_ScreenModeW, ai_ScreenModeH, main_GamePath,
                path) != 0) {
      d2_MainWindow = (int)main_Window;
      di_MaxX = d2_ScreenWidth - 8;
      di_MaxY = d2_ScreenHVar;
      d2_CreateItemListSurfaces();
      sv_PumpMessages();
      return 1;
    }
  }
  return 0;
}
#endif

#define SB_MEMORY                                                              \
  10000000 /* sb_Init's buffer size in bytes (a constant of the original) */
#define ANIM_CACHE_BYTES 0x400000 /* 4 MB: d3anim_CacheMax is set again here */

/* 0x532160, main_OpenEngine: loads the text definitions ("<GamePath>die_gilde_add_on_text.def": txt_LoadIncludes, or txt_OpenText when main_TextReopen is set), shows the loading screen form
   "Misc\Loading_main" (window 1 above the bottom edge, window 0 at the top of the screen) while the history lists, the net states, the data tables, the effect slots, the icon names and the item
   prices are initialised, starts the sound (sound bank, 3D sound, "system.sbf", the "include_sfx.ini" of the program directory) and the music, then the game modules (sv's tick callback,
   scene universes, characters, snow mipmaps, the AI, the hmt tables), waits for the black fade ("BLACK") by running the frame loop 0x5309a0, clears the player profile and registers the
   event commands; returns 1. Reasoned: the item prices are called only for their (discarded) results' side effects, the order follows the original */
int main_OpenEngine(void) {
  char tmp[260], tmp2[260];
  int f;
  struct D2FADE *fade;

  d2_CutsceneActive = 1;
  if (main_TextReopen != 0) {
    sprintf(tmp, "%s%s", main_GamePath, "die_gilde_add_on_text.def");
    txt_OpenText(tmp, 0);
  } else {
    sprintf(tmp, "%s%s", main_GamePath, "die_gilde_add_on_text.def");
    if (txt_LoadIncludes(tmp) == 0)
      err_Message("main_OpenEngine(): could not open txt-engine!");
  }
  hst_ResetLists();
  d2_ClearScreen();
  f = d2_OpenForm(0, 0, "Misc\\Loading_main");
  d2_PlaceWindow(d2_Views_jzo5[f].wins[0], 3);
  d2_MoveObj(0, d2_ScreenHVar - d2_WinsTbl[d2_Views_jzo5[f].wins[1]].h - 0x30,
             d2_WinsTbl[d2_Views_jzo5[f].wins[1]].parent);
  d2_PlaceWindow(d2_Views_jzo5[f].wins[1], 1);
  io_PrintText((intptr_t)"$ADie Gilde - Gold Edition - Version 2.05$X");
  net_Connect(0, 0);
  ai_InitStates();
  ai_ClearTurnTable();
  sprintf(tmp, "%sdata\\", main_GamePath);
  gm_LoadTables(tmp);
  unk_ResetEffectSlots();
  unk_LoadIconNames();
  ai_FreeSettings();
  gm_ItemPrice(0x1d5, 100);
  gm_ItemPrice(0x1d7, 100);
  gm_ItemPrice(0x1d4, 100);
  gm_ItemPrice(0x1da, 100);
  gm_ItemPrice(0x1d9, 100);
  gm_ItemPrice(0x1d6, 100);
  gm_ItemPrice(0x1d8, 100);
  if (snd_SfxEnabled != 0) {
    sfx_Startup();
    if (sb_Init(SB_MEMORY, 0x30, 2, 0x10, 0xac44) != 0) {
      snd_SfxEnabled = 0;
      snd_MusicEnabled = 0;
    }
    d3snd_Init(0x40);
    d3sndw_Init(0x30);
    sprintf(tmp, "%ssfx\\", main_GamePath);
    sb_SetPath(tmp);
    snd_SystemBank = sb_LoadSampleBank("system.sbf", 0);
    sprintf(tmp2, "%s\\include_sfx.ini", main_AppDir);
    main_PreloadSound(tmp2);
  }
  if (snd_MusicEnabled != 0) {
    msx_Init(2, 0x10, 0xac44);
    sprintf(tmp, "%smsx\\", main_GamePath);
    msx_SetPath(tmp);
  }
  ai_ApplyVolumes();
  sv_InitTick();
  init_ResetSceneUniverses();
  ch_Open();
  d3t_CreateSnowMipmaps();
  ai_Init();
  ahm_LoadPrototypes(main_HmtMode);
  if (main_HmtBuild != 0)
    hmt_CreateBinaryFile();
  main_HmtBuild = 0;
  hmt_Init();
  cm_InitOrderChances();
  d2_CloseView(f);
  fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 1);
  while ((fade->flags & 4) == 0)
    sv_RunFrame(0, 0x24087);
  d2_ReleaseFade(fade);
  D3_ZERO_AT(
      &init_PlayerProfileData,
      0x8c); /* the original's inline-asm clear (it makes the ebp frame) */
  main_ScreenOpen = 1;
  evt_Init();
  evtc_Register();
  ocmd_Register();
  chc_Register();
  sndc_Register();
  d3e_Resolve = evt_GetStartScript;
  d3anim_CacheMax = ANIM_CACHE_BYTES;
  ai_ApplyOptions();
  sv_PumpMessages();
  return 1;
}
/* 0x5324f0, creates and shows the game window (sdl3_CreateWindow): title " <version text>" built by
   main_BuildVersionString into the program's version buffer at ls_stPathSave + 0x120; a borderless window over the
   display for the full screen mode, else a
   captioned window that is resized so its client area is ai_ScreenModeW x ai_ScreenModeH and centred on the work
   area; returns 1 on success. The port's MINIMIZED (main_Minimized): shown minimised and not activated */

int main_CreateWindow(HINSTANCE inst, int unused, int mode) {
  RECT rc, work;
  char title[0x80];
  int w, h, nw, nh;

  main_BuildVersionString(ls_stPathSave.version);
  sprintf(title, " %s", ls_stPathSave.version);
  SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
  w = work.right - work.left;
  h = work.bottom - work.top;
  if (mode == MAIN_MODE_FULLSCREEN) {
    work.top = 0;
    work.left = 0;
    w = work.right;
    h = work.bottom;
  }
  /* its Win32 handle: everything below and the rest of the game use it */
  main_Window = sdl3_CreateWindow(title, mode == MAIN_MODE_FULLSCREEN, main_Minimized, work.left, work.top, w, h);
  if (main_Window == 0)
    return 0;
  /* MINIMIZED: SDL has shown it. Not sized here (a minimised window's client area is empty, and SetWindowPos would
     activate it): main_OpenScreen gives it its place for when it is restored (main_PlaceWindow). It never gets the
     focus, so no focus event makes it inactive: it starts so, as a window that lost the focus */
  if (main_Minimized != 0) {
    main_ActivateApp(0);
    return 1;
  }
  ShowWindow(main_Window, SW_SHOW);
  UpdateWindow(main_Window);
  SetFocus(main_Window);
  if (mode != MAIN_MODE_FULLSCREEN) {
    GetClientRect(main_Window, &rc);
    nw = ai_ScreenModeW - rc.right + w;
    nh = ai_ScreenModeH - rc.bottom + h;
    MoveWindow(main_Window, abs(w - nw) / 2, abs(h - nh) / 2, nw, nh, 1);
    SetWindowPos(main_Window, 0, 0, 0, 0, 0, 3);
  }
  return 1;
}
/* 0x532700, starts a city game: the scene / lists are reset, the town `name` is initialised, the city file "gamedata/cities/<name>.CTY" (".NET" for a network game: net != 0) is written through ls_SaveGame
   after the game clock is set to the start (year 0, hour 6, minute 0), the characters, buildings and objects are cleared and the scene "scenes/*ChooseCity.ed3" (language 0) or
   "scenes/*ChooseCity_Europa.ed3" is loaded */

void main_StartCityGame(char *name, int net) {
  char path[260];

  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3if_Reset();
  init_InitTown(name);
  if (net != 0)
    sprintf(path, "%s/%s.NET", main_CitiesDir, name);
  else
    sprintf(path, "%s/%s.CTY", main_CitiesDir, name);
  ai_Time_rec.year = 0;
  ai_Time_rec.hour = 6;
  ai_Time_rec.min = 0;
  ls_SaveGame(path, "city", 2);
  gm_ResetCharacters();
  gm_ClearBuildings();
  gm_ClearObjects();
  init_FreeScenes();
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3if_Reset();
  if (ls_GetLanguage() == 0) {
    d3_LoadScene("scenes/*ChooseCity.ed3", 0, 0);
    return;
  }
  d3_LoadScene("scenes/*ChooseCity_Europa.ed3", 0, 0);
}

/* 0x5327e0, the player count dialog (the form "Menu\CHOOSE_PLAYERCOUNT"): a count slider (at least 2, started from ai_NumPlayers), the heading text 0x1ab5 and the "%s$A%s" texts 0x7d / 0x7e; runs the
   frame loop 0x5309a0 until a button is pressed (button 0 = ok: stores the slider value in ai_NumPlayers and returns 1, right mouse button / button 1 = cancel); returns 1 for ok, 0 for cancel */
int main_PlayerCountDialog(void) {
  int ok, form, slider, run;

  ok = 0;
  form = d2_OpenForm(0, 0, "Menu\\CHOOSE_PLAYERCOUNT");
  d2_CentreViewWindows(form);
  slider = d2_GetWinObj(form, 0, 0);
  ai_NumPlayers = max(MAIN_NET_PLAYERS_MIN, ai_NumPlayers);
  d2_SetObjValue(slider, MAIN_NET_PLAYERS_MIN, MAIN_NET_PLAYERS_MAX, ai_NumPlayersW & 0xff);
  d2_SetPointerSprite(0, 0);
  d2_SetForm(form, 1);
  io_PrintText(TXT_M0_SPIELERANZAHL);
  d2_SetForm(form, 2);
  io_PrintText((intptr_t)"%s$A%s", TXT_BUTTON_WEITER, TXT_BUTTON_ZURUECK);
  run = sv_RunFrame(main_PlayerCountDialog, 0x24087);
  while (run != 0) {
    if (dm_L.rup != 0)
      sv_PopRequest = 1;
    if (d2_ClickId == 1) {
      sv_PopRequest = 1;
    } else if (d2_ClickId == D2CLICK_TEXT) {
      ai_NumPlayers = d2_GetObjValue(slider);
      d2_SetViewEnabled(form, 0);
      ok = 1;
      sv_PopRequest = 1;
    }
    run = sv_RunFrame(main_PlayerCountDialog, 0x24087);
  }
  if (form != -1)
    d2_CloseView(form);
  return ok;
}

extern int d2_PointerObj, d2_LastWindow;

/* the port's: the host's game after the player count and the city are chosen (main_HostNetworkGame, and HOST=
   on the command line, which skips both dialogs): the save name "<gamedata/cities>/<city>.net", the host address
   127.0.0.1, GAME_HOST, the network game record in ls_stPathSave.net and cm_GameNet, the view */
static void main_SetupHostGame(void) {
  int i;
  char c;

  sprintf(main_NetSaveName_str, "%s/%s.net", main_CitiesDir, ai_CityName);
  strcpy(main_NetHost, "127.0.0.1");
  ai_GameFlags |= GAME_HOST;
  ls_stPathSave.net.players = ai_NumPlayers;
  ls_stPathSave.net.size = NETHDR_SIZE;
  ls_stPathSave.net.type = NETHDR_TYPE;
  ls_stPathSave.net.version = NETHDR_NEW;
  ls_stPathSave.net.port = ls_stPathSave.port;
  i = 0;
  do {
    c = ai_aDataPathname[0x220 + i];
    ls_stPathSave.net.name[i] = c;
    i++;
  } while (c != 0);
  memcpy(&cm_GameNet.info.game, &ls_stPathSave.net, sizeof(NETHDR));
  cm_GameNet.flags = UDP_GAME_NEW;
  d3_SetViewport((float)(sv_ViewRectRight - sv_ViewRectLeft),
                 (float)(sv_ViewRectBottom - sv_ViewRectTop),
                 (float)sv_ViewRectLeft, (float)sv_ViewRectTop, d3_fZNear,
                 d3_flFarZ, d3_ScaleXVal, d2_ScreenWidth, d2_ScreenHVar);
}

/* 0x5328f0, hosts a network game: the player count dialog (main_PlayerCountDialog), the player name / city choice (main_ChooseCity (1, 1)), then the network game record in ls_stPathSave (106 bytes at
   +0xa0: the record size 0x6a, two words of 1, the city name from ai_CityName, the player count, the word at +0x84) is filled, the save name "<gamedata/cities>/<city>.net" and the host address
   127.0.0.1 are set, the network flag 0x10 of ai_GameFlags is raised and the record is copied to main_NetGameRecord; the view is set up (d3_SetViewport) and the mode mask 0x3f stored; returns 1,
   or 0 when cancelled (the screen is cleared and picture 0x797 shown) */
int main_HostNetworkGame(void) {
  if (main_PlayerCountDialog() != 0) {
#ifdef REGUILD_TARGET_tl
    d2_HidePicture(); /* tl: the background picture (d2.c) */
#else
    main_Nothing();
#endif
    if (main_ChooseCity(1, 1) != 0) {
      main_SetupHostGame();
      return 1;
    }
  }
  d2_ClearSurface(d2_ScreenSurf);
  d2_ShowPicture(0x797);
  return 0;
}
/* the port's, main_JoinNetworkGame's host setup of the saved game main_NetSaveName_str (out of it, for HOSTLOAD= on
   the command line, which skips the dialog); returns 0 when this machine has no such save */
static int main_SetupHostSaved(void) {
  LSHDR hdr;
  char path[260];
  VFSFILE *f;

  main_NetSavePath(path, main_NetSaveName_str, "SAV");
  f = vfs_Tfopen(path, "rb", vfs_Root);
  if (f == 0)
    return 0;
  ls_ReadSaveHeader(f, &hdr);
  ai_NumPlayers = hdr.players;
  strcpy(main_NetHost, "127.0.0.1");
  ai_GameFlags |= (GAME_HOST | GAME_NETSAVED);
  ls_stPathSave.net.players = hdr.players;
  ls_stPathSave.net.size = NETHDR_SIZE;
  ls_stPathSave.net.type = NETHDR_TYPE;
  ls_stPathSave.net.version = NETHDR_SAVED;
  ls_stPathSave.net.port = ls_stPathSave.port;
  strcpy(ls_stPathSave.net.name, hdr.player);
  strcpy(ls_stPathSave.net.save, main_NetSaveName_str);
  memcpy(ls_stPathSave.net.party, hdr.party, sizeof(hdr.party));
  memcpy(&cm_GameNet.info.game, &ls_stPathSave.net, sizeof(NETHDR));
  memset(&cm_JoinChar, 0, sizeof(CMJOIN));
  cm_JoinChar.char164 = hdr.char164;
  cm_GameNet.flags = UDP_GAME_SAVED;
  cm_JoinChar.char09 = hdr.char09;
  strcpy(cm_JoinChar.text1, hdr.charText1);
  if (hdr.version >= 0x10054) {
    strcpy(cm_JoinChar.text2, hdr.charText2);
    cm_JoinChar.char0c = hdr.char0c;
    cm_JoinChar.char54 = hdr.char54;
  }
  vfs_fclose(f);
  return 1;
}

/* 0x532a70, joins a saved network game: asks for the game (ai_JoinGameWindow), opens "gamedata/network/<name>.SAV" (vfs_Tfopen, "rb"), reads its header (ls_ReadSaveHeader) and fills
   the network game record ls_stPathSave.net (its save name and party table) and cm_GameNet from it, the host 127.0.0.1, the network flags 0x50 and the joined character cm_JoinChar
   (version >= 0x10054: the second text and two more fields); returns 1 on success */
int main_JoinNetworkGame(void) { return ai_JoinGameWindow() != 0 && main_SetupHostSaved(); }
/* 0x532c30, the "Menu\CHOOSENETWORK_IP" dialog: asks for the host address (the INI value [Network] Host, default 127.0.0.1), stores the entered address in 0x75e1c0 and in the INI file 0x75e480; returns 1 when
   confirmed. The port's: the address may name a host on the internet and its port ("host:port", main_JoinAddress) */

int main_EnterHostAddress(void) {
  char buf[260];
  int r, f, ed, ok, run, i;
  char *s;
  char c;

  r = 0;
  GetPrivateProfileStringA("Network", "Host", "127.0.0.1", buf, 0x104,
                           ai_OptionsFileArray);
  f = d2_OpenForm(0, 0, "Menu\\CHOOSENETWORK_IP");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 2);
  io_PrintText(TXT_OPTIONEN_NETZWERK_JOINEN);
  d2_SetForm(f, 0);
  ed = d2_GetWinObj(f, 0, 0);
  d2_SetObjValue(ed, buf);
  d2_SetForm(f, 1);
  ok = d2_GetWinObj(f, 1, io_PrintText(TXT_OPTIONEN_NETZWERK_JOINEN + 2));
  run = sv_RunFrame(main_EnterHostAddress, 0x24087);
  while (run != 0) {
    if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE)
      sv_PopRequest = 1;
    if ((d2_ClickId != -1 || dii_Last == DIK_RETURN) &&
        (d2_PointerObj == ok || dii_Last == DIK_RETURN)) {
      r = 1;
      s = (char *)d2_GetObjValue(ed);
      strcpy(buf, s);
      i = 0;
      do {
        c = buf[i];
        main_NetHost[i] = c;
        i++;
      } while (c != 0);
      WritePrivateProfileStringA("Network", "Host", buf, ai_OptionsFileArray);
      /* the port's: no earlier game's record; the host's answer gives it (main_FindDirectGame) */
      memset(&cm_GameNet, 0, sizeof(cm_GameNet));
      sv_PopRequest = 1;
    }
    run = sv_RunFrame(main_EnterHostAddress, 0x24087);
  }
  d2_CloseView(f);
  return r;
}

/* 0x532da0, the network game search window "Menu\SEARCH_NETWORK": every 1.5 s (the clock d3_Time) or on the
   refresh button (btn[1]) it scans the LAN (udp_FindServers, port 12345, 3 s, up to 8 hosts) under the message
   txt 0x1cb1 and lists each host's game: its city arms ("_STADTWAPPEN_<city>", "_STADTWAPPEN_BERLIN" without
   one), the host, the name and the players (txt 0x1cbc). saved 0 lists the new games (0x3f), saved 1 the saved
   ones (0x7f) whose "Gamedata\network\<save>.SAV" holds the same party table; a full new game is disabled. The
   join button (btn[0], enabled while one is selected) copies the chosen host into main_NetHost (the "Network"
   "Host" option) and its record into cm_GameNet and, for a saved game, the city, the save name and the joined
   character cm_JoinChar from the save's header (as main_JoinNetworkGame); btn[2] opens main_EnterHostAddress.
   Returns 1 when a game was chosen. */
int d2_RemoveWindowObjects();
/* the port's, main_SearchNetworkGame's join of the saved game rec (out of it, for main_FindDirectGame too): the
   city, the save name, GAME_NETSAVED and the joined character cm_JoinChar from this machine's own save's header */
static void main_JoinSaved(const UDPSERVER *rec) {
  LSHDR joined;
  char path[260];
  VFSFILE *fp;

  strcpy(ai_CityName, rec->info.game.name);
  strcpy(main_NetSaveName_str, rec->info.game.save);
  strcpy(ls_stPathSave.net.save, rec->info.game.save);
  ai_GameFlags |= GAME_NETSAVED;
  main_NetSavePath(path, main_NetSaveName_str, "SAV");
  memset(&joined, 0, sizeof(LSHDR));
  fp = vfs_Tfopen(path, "rb", vfs_Root);
  if (fp != 0) {
    ls_ReadSaveHeader(fp, &joined);
    vfs_fclose(fp);
  }
  memset(&cm_JoinChar, 0, sizeof(CMJOIN));
  cm_JoinChar.char164 = joined.char164;
  cm_JoinChar.char09 = joined.char09;
  strcpy(cm_JoinChar.text1, joined.charText1);
  if (joined.version >= 0x10054) {
    strcpy(cm_JoinChar.text2, joined.charText2);
    cm_JoinChar.char0c = joined.char0c;
    cm_JoinChar.char54 = joined.char54;
  }
}

/* 0x532da0, the network game search window "Menu\SEARCH_NETWORK": every 1.5 s (the clock d3_Time) or on the
   refresh button (btn[1]) it scans the LAN (udp_FindServers, port 12345, 3 s, up to 8 hosts) under the message
   txt 0x1cb1 and lists each host's game: its city arms ("_STADTWAPPEN_<city>", "_STADTWAPPEN_BERLIN" without
   one), the host, the name and the players (txt 0x1cbc). saved 0 lists the new games (0x3f), saved 1 the saved
   ones (0x7f) whose "Gamedata\network\<save>.SAV" holds the same party table; a full new game is disabled. The
   join button (btn[0], enabled while one is selected) copies the chosen host into main_NetHost (the "Network"
   "Host" option) and its record into cm_GameNet and, for a saved game, the city, the save name and the joined
   character cm_JoinChar from the save's header (as main_JoinNetworkGame); btn[2] opens main_EnterHostAddress.
   Returns 1 when a game was chosen. */
int main_SearchNetworkGame(int saved) {
  char name[0x80];
  char key[0x80];
  LSHDR hdr;     /* the header of a listed saved game */
  int ent[8][3]; /* per host: its picture object, its text window */
  char path[260];
  UDPSERVER recs[8];
  VFSFILE *fp;
  unsigned ts;
  int ret, redraw, ok, f, btn[4], h, n, i, k, list, obj, sel, y;
  char c;

  ret = 0;
  redraw = 1;
  ts = d3_Time;
  list = -1;
  f = d2_OpenForm(0, 0, "Menu\\SEARCH_NETWORK");
  d2_PlaceViewWindows(f, 1);
  d2_PlaceMainWindow(f, 2);
  d2_SetForm(f, 0);
  sv_FitForm(d2_LastWindow);
  d2_SetForm(f, 1);
  io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE);
  d2_SetForm(f, 3);
  sv_ButtonRow(d2_LastWindow, 0, btn, 3,
               txt_Ptrs[TXT_OPTIONEN_NETZWERK_BUTTON_CONNECT],
               txt_Ptrs[TXT_OPTIONEN_NETZWERK_BUTTON_REFRESH],
               txt_Ptrs[TXT_OPTIONEN_NETZWERK_BUTTON_DIRECT]);
  d2_SetObjEnabled(btn[0], 0);
  if (sv_RunFrame(main_SearchNetworkGame, 0x24087) != 0) {
    do {
      if ((unsigned)d3_Time > ts + 0x5dc || redraw) {
        ok = 1;
        d2_CutsceneActive = 1;
        h = sv_OpenMessageBox(
            (intptr_t)txt_Ptrs[TXT_OPTIONEN_NETZWERK_SUCHE_SERVER], 0);
        n = udp_FindServers(UDP_PORT, UDP_SCAN_MS, recs, 8);
        d2_CloseView(h);
        d2_CutsceneActive = 0;
        d2_SetForm(f, 2);
        d2_RemoveWindowObjects(d2_LastWindow, 1);
        if (list != -1)
          d2_RadioClear(list);
        list = d2_CreateRadioGroup(0);
        for (i = 0; i < n; i++) {
          ent[i][0] = -1;
          if ((recs[i].flags == UDP_GAME_NEW && saved != 0) ||
              (recs[i].flags == UDP_GAME_SAVED && saved == 0))
            continue;
          if (recs[i].flags == UDP_GAME_NEW) {
            strcpy(name, recs[i].info.game.name);
          } else {
            main_NetSavePath(path, recs[i].info.game.save, "SAV");
            fp = vfs_Tfopen(path, "rb", vfs_Root);
            if (fp != 0) {
              ok = 1;
              ls_ReadSaveHeader(fp, &hdr);
              for (k = 0; k < hdr.players; k++) {
                if (recs[i].info.game.party[k] != hdr.party[k]) {
                  ok = 0;
                  break;
                }
              }
              vfs_fclose(fp);
            } else
              ok = 0;
            strcpy(name, recs[i].info.game.name);
          }
          if (ok == 0) {
            ent[i][0] = -1;
            continue;
          }
          strupr(name);
          sprintf(key, "_STADTWAPPEN_%s", name);
          h = d2_FindPic(key);
          if (h == -1)
            h = d2_FindPic("_STADTWAPPEN_BERLIN");
          d2_SetForm(f, 2);
#ifdef REGUILD_TARGET_tl /* the TL's y is the rows' induction variable (tl:0x521532 add esi,0x80: i * 128 is strength-reduced, i << 7 is not) */
          y = i * 128;
#else
          y = i << 7;
#endif
          obj = d2_WinOpenPic(8, y, h, d2_LastWindow);
          ent[i][0] = obj;
          d2_Objs_ptr[obj].interactive = 1;
          if (recs[i].flags == UDP_GAME_NEW &&
              recs[i].info.game.joined >= recs[i].info.game.players)
            d2_SetObjEnabled(obj, 0);
          d2_Objs_ptr[obj].style = 3;
          d2_RadioAdd(list, obj);
          ent[i][1] = d2_CreateChildWindow(0x88, y + 0xc, 0x190, 0x78, 0x10,
                                           d2_LastWindow);
          d2_SetObjFont(d2_WinsTbl[d2_LastWindow].parent, 0x53);
          io_PrintText(TXT_OPTIONEN_NETZWERK_GAME_INFO, recs[i].ip,
                       recs[i].info.game.name, recs[i].info.game.players);
        }
        redraw = 0;
        ts = d3_Time;
      }
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE)
        sv_PopRequest = 1;
      if (d2_ClickId != -1) {
        if (d2_PointerObj == btn[0]) {
          sel = d2_arRadios[list].sel;
          if (sel != -1) {
            strcpy(main_NetHost, recs[sel].ip);
            WritePrivateProfileStringA("Network", "Host", main_NetHost,
                                       ai_OptionsFileArray);
            sv_PopRequest = 1;
            ret = 1;
            memcpy(&cm_GameNet, &recs[sel], sizeof(cm_GameNet));
            if (saved != 0 && recs[sel].flags == UDP_GAME_SAVED) {
              main_JoinSaved(&recs[sel]);
            }
          }
        } else if (d2_PointerObj == btn[1]) {
          redraw = 1;
        } else if (d2_PointerObj == btn[2]) {
          d2_SetViewEnabled(f, 0);
          if (main_EnterHostAddress() != 0) {
            sv_PopRequest = 1;
            ret = 1;
          }
          d2_SetViewEnabled(f, 1);
        }
      }
      if (d2_arRadios[list].sel != -1)
        d2_SetObjEnabled(btn[0], 1);
      else
        d2_SetObjEnabled(btn[0], 0);
    } while (sv_RunFrame(main_SearchNetworkGame, 0x24087) != 0);
    if (list != -1)
      d2_RadioClear(list);
  }
  d2_CloseView(f);
  return ret;
}
/* 0x533470, the client side network dialog "Menu\CHOOSENETWORK": two buttons in a radio group (keyboard
   navigation), b1 joins the saved game main_NetSaveName_str (main_JoinNetworkGame), b2 searches the LAN for a saved
   game (main_SearchNetworkGame (1)); the right mouse button / Escape (DIK_ESCAPE) closes it. Returns 1 when a
   game was chosen. */

int main_ChooseNetworkGame(void) {
  int r, f, b1, b2, g;

  r = 0;
  f = d2_OpenForm(0, 0, "Menu\\CHOOSENETWORK");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 0);
  io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE);
  b1 = d2_GetWinObj(f, 0, io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE + 4));
  b2 = d2_GetWinObj(f, 0, io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE + 5));
  g = d2_CreateRadioGroup(2, b1, b2);
  if (sv_RunFrame(main_ChooseNetworkGame, 0x24087) != 0) {
    do {
      d2_MenuNavigate(g);
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE) {
        sv_PopRequest = 1;
        r = 0;
      }
      if (d2_ClickId != -1) {
        if (d2_PointerObj == b1) {
          d2_SetViewEnabled(f, 0);
          if (main_JoinNetworkGame() != 0) {
            sv_PopRequest = 1;
            r = 1;
          }
          d2_SetViewEnabled(f, 1);
        } else if (d2_PointerObj == b2) {
          d2_SetViewEnabled(f, 0);
          if (main_SearchNetworkGame(1) != 0) {
            sv_PopRequest = 1;
            r = 1;
          }
          d2_SetViewEnabled(f, 1);
        }
      }
    } while (sv_RunFrame(main_ChooseNetworkGame, 0x24087) != 0);
  }
  d2_RadioClear(g);
  d2_CloseView(f);
  return r;
}
/* 0x5335b0, the network main menu "Menu\CHOOSENETWORK": three buttons in a radio group (keyboard navigation),
   b1 hosts a new game (ai_GameFlags 5, main_HostNetworkGame), b2 searches the LAN for a new game (ai_GameFlags 5,
   main_SearchNetworkGame (0)), b3 opens the client dialog (ai_GameFlags 4, main_ChooseNetworkGame); the mission
   mode is set to 0xfe first, the right mouse button / Escape (DIK_ESCAPE) closes it. Returns 1 when a game was
   started. */

int main_NetworkMenu(void) {
  int r, f, b1, b2, b3, g;

  r = 0;
  f = d2_OpenForm(0, 0, "Menu\\CHOOSENETWORK");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 0);
  io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE);
  b1 = d2_GetWinObj(f, 0, io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE + 1));
  b2 = d2_GetWinObj(f, 0, io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE + 2));
  b3 = d2_GetWinObj(f, 0, io_PrintText(TXT_OPTIONEN_NETZWERK_MENUE + 3));
  g = d2_CreateRadioGroup(3, b1, b2, b3);
  ai_MissionMode = -2;
  if (sv_RunFrame(main_NetworkMenu, 0x24087) != 0) {
    do {
      d2_MenuNavigate(g);
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE) {
        sv_PopRequest = 1;
        r = 0;
      }
      if (d2_ClickId != -1) {
        if (d2_PointerObj == b1) {
          ai_GameFlags = (GAME_NEW | GAME_NETWORK);
          d2_SetViewEnabled(f, 0);
          if (main_HostNetworkGame() != 0) {
            sv_PopRequest = 1;
            r = 1;
          }
          d2_SetViewEnabled(f, 1);
        } else if (d2_PointerObj == b2) {
          ai_GameFlags = (GAME_NEW | GAME_NETWORK);
          d2_SetViewEnabled(f, 0);
          if (main_SearchNetworkGame(0) != 0) {
            sv_PopRequest = 1;
            r = 1;
          }
          d2_SetViewEnabled(f, 1);
        } else if (d2_PointerObj == b3) {
          ai_GameFlags = GAME_NETWORK;
          d2_SetViewEnabled(f, 0);
          if (main_ChooseNetworkGame() != 0) {
            sv_PopRequest = 1;
            r = 1;
          }
          d2_SetViewEnabled(f, 1);
        }
      }
    } while (sv_RunFrame(main_NetworkMenu, 0x24087) != 0);
  }
  d2_RadioClear(g);
  d2_CloseView(f);
  return r;
}
/* 0x533740, the money amount dialog (a number input 0x472390 (0x20, 0x60, 0x26c, 400, 0x15) with the text "$3ABetrag:%m", range 0 .. 10000): runs 0x5309a0 until closed */

void main_MoneyDialog(void) {
  int dlg, ed, run;

  d2_rRectDirty.right = 0;
  d2_rRectDirty.left = 1;
  d2_rRectDirty.top = 1;
  d2_rRectDirty.bottom = 2;
  dlg = d2_CreateWindow(0x20, 0x60, 0x26c, 400, 0x15);
  ed = d2_GetWinObj(-1, dlg, io_PrintText((intptr_t)"$3ABetrag:%m"));
  d2_SetObjValue(ed, 0, 10000, 0);
  run = sv_RunFrame(main_MoneyDialog, 0x24087);
  while (run != 0) {
    if (dii_Last == DIK_ESCAPE)
      sv_PopRequest = 1;
    run = sv_RunFrame(main_MoneyDialog, 0x24087);
  }
  d2_RemoveWindow(dlg);
}
/* 0x5337f0, creates a menu button (0x46bf10 (0x20, n * 0x2b + 10, 0xbf, text, form), text centred, width 300) for the row n of a dialog */

int main_MenuButton(int n, char *text, int form) {
  int b;

  b = d2_WinCreateSlider(0x20, n * 0x2b + 10, 0xbf, text, form);
  d2_Objs_ptr[b].centred = 1;
  d2_SetObjWidth(b, 300);
  return b;
}

/* 0x533850, "main_Menue": the main menu ("MENU\MAIN_MENU"): fades to black, loads the city scene
   ("scenes/*ChooseCity.ed3", "..._Europa.ed3" for language 1 and up) and the player selection scene
   "scenes/*spielerauswahl.ed3", sets the full screen viewport, clears the player profile, builds the 9 buttons
   (main_MenuButton: new game, load, tutorial, network, game options, gfx / sfx options or with main_DevMenu the data
   tools "Create Save with INI" / "Create Save for Network" / "Check Textfile", credits, quit), starts one of three
   menu songs and runs the screen loop until a choice pops it; then it clears both scenes and lets the song fade
   out. */
void main_Menue(void) {
  D2FADE *fade;
  char again;
  int f, grp, win;
  int bnew, bload, btut, bnet, bopt3, bcred, bquit, bopt1, bopt2, bini,
      bnetsave, bcheck;
  char ini[260], path[260], ini2[260], path2[260];
  char city[0x60], city2[0x60];

  bopt1 = -1;
  bopt2 = -1;
  bini = -1;
  bnetsave = -1;
  bcheck = -1;
  sv_PumpMessages();
  di_GetMouse();
  dii_Last = 0;
  evt_ResetNoGroup();
  fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0, 1);
  while ((fade->flags & 4) == 0)
    sv_RunFrame(0, 0x24087);
  d2_CutsceneActive = 1;
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3if_Reset();
  if (ls_GetLanguage() == 0)
    d3_LoadScene("scenes/*ChooseCity.ed3", 0, 0);
  else
    d3_LoadScene("scenes/*ChooseCity_Europa.ed3", 0, 0);
  sv_PumpMessages();
  d3if_SelectScene(1, 0);
  d3if_Reset();
  if (d3_LoadScene("scenes/*spielerauswahl.ed3", 0, 0) == 0)
    err_Message("main_Menue:Could not load 3D-scene...");
  d3_SetViewport((float)d2_ScreenWidth, (float)d2_ScreenHVar, 0.0f, 0.0f, d3_fZNear,
                 d3_flFarZ, d3_ScaleXVal, d2_ScreenWidth, d2_ScreenHVar);
  sv_FrameBase = sv_FrameDepth + 1;
  ai_GameFlags = 0;
  D3_ZERO_AT(&init_PlayerProfileData,
             0x8c); /* the profile and the bytes after it up to 0x75e62c */
  d2_rRectDirty.left = d2_ScreenWidth;
  d2_CutsceneActive = 0;
  d2_rRectDirty.right = 0;
  d2_rRectDirty.top = 0;
  d2_rRectDirty.bottom = d2_ScreenHVar;
  d2_ClearScreen();
  d2_ShowPicture(0x797);
  again = 0;
  f = d2_OpenForm(0, 0, "MENU\\MAIN_MENU");
  d2_PlaceMainWindow(f, 3);
  d2_SetForm(f, 0);
  win = d2_LastWindow;
  bnew = main_MenuButton(0, txt_Ptrs[TXT_OPTIONEN_MENUE_NEW], win);
  bload = main_MenuButton(1, txt_Ptrs[TXT_OPTIONEN_MENUE_LOAD], win);
  btut = main_MenuButton(2, txt_Ptrs[TXT_TUTORIAL_MAIN_MENU], win);
  bnet = main_MenuButton(3, txt_Ptrs[TXT_OPTIONEN_MENUE_NETWORK], win);
  bopt3 = main_MenuButton(4, txt_Ptrs[TXT_OPTIONEN_MENUE_GAME], win);
  bcred = main_MenuButton(7, txt_Ptrs[TXT_OPTIONEN_MENUE_CREDITS], win);
  bquit = main_MenuButton(8, txt_Ptrs[TXT_OPTIONEN_MENUE_PROG_EXIT], win);
  if (main_DevMenu == 0) {
    bopt1 = main_MenuButton(5, txt_Ptrs[TXT_OPTIONEN_MENUE_GFX], win);
    bopt2 = main_MenuButton(6, txt_Ptrs[TXT_OPTIONEN_MENUE_SFX], win);
    grp = d2_CreateRadioGroup(9, bnew, bload, btut, bnet, bopt3, bopt1, bopt2,
                              bcred, bquit);
  } else {
    bini = main_MenuButton(4, "Create Save with INI", win);
    bnetsave = main_MenuButton(5, "Create Save for Network", win);
    bcheck = main_MenuButton(6, "Check Textfile", win);
    grp = d2_CreateRadioGroup(9, bnew, bload, btut, bnet, bopt3, bini, bnetsave,
                              bcred, bquit);
  }
  if (snd_MusicEnabled != 0) {
    switch (rng_PresRand() % 3) { /* the port's: the music's draw (rng.h), rand() in the original */
    case 0:
      main_MenuSong = msx_Play("cd1\\Rittersleut.mp3", 1);
      break;
    case 1:
      main_MenuSong = msx_Play("cd1\\MauerUndTor.mp3", 1);
      break;
    case 2:
      main_MenuSong = msx_Play("cd2\\KraeuterUndPhiolen.mp3", 1);
      break;
    }
  }
  d2_ReleaseFade(fade);
  d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 10);
  dii_Last = 0;
  msx_SetFadeTime(2000);
  do {
    d2_MenuNavigate(grp);
    if (again != 0) {
      d2_ShowPicture(0x797);
      again = 0;
    }
    if (dm_L.lclick != 0 && d2_PointerObj != -1) {
      if (d2_PointerObj == bnew) {
        d2_EnableObject(win, 0);
#ifdef REGUILD_TARGET_tl
        d2_HidePicture(); /* tl: the background picture (d2.c) */
#else
        main_Nothing();
#endif
        hmt_Reset();
        if (main_NewSinglePlayerGame() != 0) {
          sv_PopRequest = 1;
          ai_GameFlags |= GAME_NEW;
        } else {
          d2_EnableObject(win, 1);
        }
      } else if (d2_PointerObj == btut) {
        d2_EnableObject(win, 0);
        if (ai_TutorialWindow() != 0) {
          ai_SetupTutorialPlayer();
          ai_NumPlayers = 1;
          strcpy(ai_CityName, "Tutorial");
          ai_GameFlags = (GAME_NEW | GAME_SINGLE | GAME_TUTORIAL);
          sv_PopRequest = 1;
        } else {
          d2_EnableObject(win, 1);
        }
      } else if (d2_PointerObj == bini) {
        d2_EnableObject(win, 0);
        if (ai_FilePickWindow(0x24087, 1, "$Z$[Load INI$]", main_CitiesDir,
                              ".INI", ini) != 0) {
          main_GfxFile(path, ini); /* the port's: the install's below the own folder */
          GetPrivateProfileStringA("A - ALLGEMEIN", "Stadtname", "Unknown",
                                   city, 0x60, path);
          main_StartCityGame(city, 0);
        }
        d2_EnableObject(win, 1);
      } else if (d2_PointerObj == bnetsave) {
        d2_EnableObject(win, 0);
        if (ai_FilePickWindow(0x24087, 1, "$Z$[Load INI$]", main_CitiesDir,
                              ".INI", ini2) != 0) {
          main_GfxFile(path2, ini2);
          GetPrivateProfileStringA("A - ALLGEMEIN", "Stadtname", "Unknown",
                                   city2, 0x60, path2);
          main_StartCityGame(city2, 1);
        }
        d2_EnableObject(win, 1);
      } else if (d2_PointerObj == bload) {
        d2_EnableObject(win, 0);
        if (ai_LoadGameWindow() != 0)
          sv_PopRequest = 1;
        d2_EnableObject(win, 1);
      } else if (d2_PointerObj == bnet) {
        d2_EnableObject(win, 0);
        if (main_NetworkMenu() != 0) {
          sv_PopRequest = 1;
        } else {
          d2_EnableObject(win, 1);
          ai_GameFlags = 0;
        }
      } else if (d2_PointerObj == bopt1) {
        d2_EnableObject(win, 0);
        ai_OptionsGfxScreen();
        d2_EnableObject(win, 1);
        again = 1;
        if (main_ScreenRestart != 0)
          sv_PopRequest = 1;
      } else if (d2_PointerObj == bopt2) {
        d2_EnableObject(win, 0);
        ai_OptionsSfxScreen();
        d2_EnableObject(win, 1);
      } else if (d2_PointerObj == bopt3) {
        d2_EnableObject(win, 0);
        ai_OptionsGameScreen();
        d2_EnableObject(win, 1);
      } else if (d2_PointerObj == bquit) {
        ai_GameOver = 1;
        main_QuitProgram = 1;
        sv_PopRequest = 1;
      } else if (d2_PointerObj == bcheck) {
        main_MoneyDialog();
      } else if (d2_PointerObj == bcred) {
        d2_EnableObject(win, 0);
        if (snd_MusicEnabled != 0) {
          msx_SetFadeTime(1000);
          msx_Play("cd2\\ZumGutenEnd.mp3", 1);
        }
        ai_CreditsScreen();
        d2_EnableObject(win, 1);
        if (snd_MusicEnabled != 0) {
          msx_SetFadeTime(1000);
          msx_Start(main_MenuSong, 1);
        }
      }
    }
    if (dii_Last == DIK_ESCAPE) {
      main_QuitProgram = 1;
      sv_PopRequest = 1;
    }
  } while (sv_RunFrame(main_Menue, 0x24087) != 0);
  d2_RadioClear(grp);
  d2_CloseView(f);
  d2_ClearScreen();
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3if_Reset();
  d3if_SelectScene(1, 0);
  d3if_Reset();
  msx_SetFadeTime(1000);
  if (main_MenuSong != 0) {
    msx_Stop(main_MenuSong, 1);
    d2_CutsceneActive = 1;
    while (main_MenuSong->playing != 0)
      sv_RunFrame(0, sv_FrameMask);
    Sleep(1000);
  }
  msx_SetFadeTime(5000);
}
/* 0x534040, gives the player p the start buildings: the home (kind 6, named "Home-Sweet-Home", its 0x13 objects
   shown by the character's slots, the start messages 0x15 / 0x17 / 0x18 / 0x14 to its id) and the buildings of
   the kinds 0x20 (master and owner p, three 3d messages), 0x2a, 0x1e, 0x1f, 0x12, 0x14, 0x32, 0x21, 0x19, 0x34,
   0x36 (gm_AssignBuilding); the stores (gm_Query 2, 6, 0, 0x2a) of 0x20, 0x2a, 0x32 and 0x34 get their start
   goods as one message group whose completion is awaited (cm_SendGroupState, pumping the net). */

void main_GiveStartBuildings(int p) {
  AIBLD *b;
  AIOBJ *o;
  AIOBJ *l;
  int i;

  b = gm_BuildQuery(1, 0, 6);
  if (b != 0) {
    strcpy(b->name, "Home-Sweet-Home");
    gm_AssignBuilding(b, p, p);
    l = gm_Query(b->objList, 1, 0, 0x13);
    if (l != 0)
      gm_ShowSlotObjects(b, l, p);
    cm_SendExSellObject(b->id, -1, 0x15, 1, ai_OwnPlayer, 0);
    cm_SendExSellObject(b->id, -1, 0x17, 1, ai_OwnPlayer, 0);
    cm_SendExSellObject(b->id, -1, 0x18, 1, ai_OwnPlayer, 0);
    cm_SendExSellObject(b->id, -1, 0x14, 1, ai_OwnPlayer, 0);
  }
  b = gm_BuildQuery(1, 0, 0x20);
  if (b != 0) {
    b->masterId = (unsigned short)p;
    b->owner = (unsigned short)p;
    i = 3;
    do {
      cm_SendHire(b, AICHAR_WORKER, 10, 0);
      i--;
    } while (i != 0);
    o = gm_Query(b->objList, 2, 6, 0, 0x2a);
    if (o != 0) {
      cm_BeginSendGroup();
      cm_SendExSellObject(o->objId, -1, 0x1d0, 0x19, ai_OwnPlayer, 0);
      cm_EndSendGroup();
      while (cm_SendGroupState() == 0)
        sv_PumpNet();
    }
  }
  b = gm_BuildQuery(1, 0, 0x2a);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    o = gm_Query(b->objList, 2, 6, 0, 0x2a);
    if (o != 0) {
      cm_BeginSendGroup();
      cm_SendExSellObject(o->objId, -1, 0x1d0, 0x14, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1d7, 0xf, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1d6, 0xf, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x158, 10, ai_OwnPlayer, 0);
      cm_EndSendGroup();
      while (cm_SendGroupState() == 0)
        sv_PumpNet();
    }
  }
  b = gm_BuildQuery(1, 0, 0x1e);
  if (b != 0)
    gm_AssignBuilding(b, p, p);
  b = gm_BuildQuery(1, 0, 0x1f);
  if (b != 0)
    gm_AssignBuilding(b, p, p);
  b = gm_BuildQuery(1, 0, 0x12);
  if (b != 0)
    gm_AssignBuilding(b, p, p);
  b = gm_BuildQuery(1, 0, 0x14);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    cm_SendExSellObject(b->id, -1, 0xf7, 1, ai_OwnPlayer, 0);
  }
  b = gm_BuildQuery(1, 0, 0x32);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    o = gm_Query(b->objList, 2, 6, 0, 0x2a);
    if (o != 0) {
      cm_BeginSendGroup();
      cm_SendExSellObject(o->objId, -1, 0x1cb, 10, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1cc, 10, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1d0, 10, ai_OwnPlayer, 0);
      cm_EndSendGroup();
      while (cm_SendGroupState() == 0)
        sv_PumpNet();
    }
  }
  b = gm_BuildQuery(1, 0, 0x21);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    gm_Query(b->objList, 2, 6, 0, 0x2a);
  }
  b = gm_BuildQuery(1, 0, 0x19);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    gm_Query(b->objList, 2, 6, 0, 0x2a);
  }
  b = gm_BuildQuery(1, 0, 0x34);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    o = gm_Query(b->objList, 2, 6, 0, 0x2a);
    if (o != 0) {
      cm_BeginSendGroup();
      cm_SendExSellObject(o->objId, -1, 0x1cb, 10, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1cc, 10, ai_OwnPlayer, 0);
      cm_SendExSellObject(o->objId, -1, 0x1d0, 10, ai_OwnPlayer, 0);
      cm_EndSendGroup();
      while (cm_SendGroupState() == 0)
        sv_PumpNet();
    }
  }
  b = gm_BuildQuery(1, 0, 0x36);
  if (b != 0) {
    gm_AssignBuilding(b, p, p);
    gm_Query(b->objList, 2, 6, 0, 0x2a);
  }
}

/* 0x5344f0, puts a person (the template model name n of the list TXT_M0_PERSOENLICH_CHARAKTER_LISTE_BERUFSGRUPPEN, index k) at the dummy "a" of the scene: the dummy position (0x458a20), a character object (0x403390 (b, pos)) that
   looks along the dummy's heading (0x458810 / 0x4539f0, 0x43b860), walks ("bewegung/gehen", walkSpeed 0.7), is registered as a status text plate (0x52e1c0); returns the new object or 0 */

CHARACTER *main_PlaceFamilyModel(char *dummy, char *model, int k) {
  D3OBJECT *o;
  CHARACTER *ch;
  D3VECTOR4 pos;

  o = d3_FindObject(0, 0x100, 0, dummy);
  if (o == 0)
    return 0;
  d3_PointToWorld(o, &o->pos, &pos.v);
  ch = ch_Create(model, &pos.v);
  if (ch != 0) {
    D3VECTOR dir, loc;
    dir.x = 0;
    dir.y = 0.0f;
    dir.z = 0;
    d3_DirToWorld(o, &d3_ZAxis.v, &loc);
    dir.y = d3_VecAngle(&d3_ZAxis.v, &loc);
    d3_SetObjectRot(ch->obj, &dir);
    ch_PlaceOnGround(ch, 0);
    ch->obj->owner = ch;
    d3_UpdateObject(ch->obj, 1);
    ch_PreloadAnims(ch, 1, "bewegung/gehen");
    ch->obj->pickId = 0;
    ch->walkSpeed = 0.7f;
    ch->familySlot = -1;
    ch->group = 1;
    ch->pathType = 4;
    sv_RegisterNamePlate(
        (char *)ch->obj,
        txt_Ptrs[TXT_M0_PERSOENLICH_CHARAKTER_LISTE_BERUFSGRUPPEN + k], 0);
  }
  return ch;
}
/* 0x534610, the talent choice of the character creation ("menu\choosecharacter_talent"): the five talents of
   main_Family_gw7 start at 0, the father's and the mother's profession group (group[4] / group[5]) add 63 points
   to their talent (a grandparent would add 21: the loop starts at the parents); each row shows a label (text
   0x16b7 + n), the value as a bar (sv_ValueBar, picture 0x4d9) and two arrows (0x519 down / 0x51a up) that move
   21 points between the talent and the pool of 0x7e (a talent goes no lower than its start, no higher than
   126). The ok button (enabled with the pool spent) stores the five values as bytes in the profile
   (init_PlayerProfileData.talents), the start tools of the parents' groups (init_PlayerProfileData tool1 / tool2) and the
   family record; returns 1 when confirmed. */
/* tl:0x5229b0, draft: the image indexes the talent and button arrays by i (esp + esi*4 / esi*8), ours walks
   pointers (strength reduction; ebx / ebp swapped for the 1 and the form) */
int main_ChooseTalents(void) {
  MAINFAMILY fam;
  /* clang-format off */
  int btn[14];                        /* per talent the down and the up arrow (@original 14: the frame is 0x7c) */
  /* clang-format on */
  int pts, sel, f, again, r, i, w, row, id, v;

  again = 1;
  r = 0;
  /* clang-format off */
  memset(main_Family_gw7.talent, 0, 6 * sizeof(int));  /* @original six ints: one past the five talents */
  /* clang-format on */
  fam = main_Family_gw7;
  pts = 0x7e;
  sel = -1;
  for (i = 4; i < 6; i++) {
    if (i < 4)
      fam.talent[fam.group[i]] += 21.0f;
    else
      fam.talent[fam.group[i]] += 63.0;
  }
  main_Family_gw7 = fam;
  f = d2_OpenForm(0, 0, "menu\\choosecharacter_talent");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 0);
  sv_FitForm(d2_LastWindow);
  d2_SetForm(f, 2);
  io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER_TALENTE);
  if (sv_RunFrame(main_ChooseTalents, 0x12d6) != 0) {
    do {
      if (dm_L.rup != 0)
        sv_PopRequest = 1;
      if (again) {
        d2_SetForm(f, 1);
        io_PrintText((intptr_t)"$C$A");
#ifdef REGUILD_TARGET_tl /* the TL counts the rows with i and derives the row's y w from it (tl:0x522ad1 xor esi,esi;
                        w strength-reduced, i the index) */
        for (i = 0; i < 5; i++) {
          w = i * 0x25 + 0x1c;
          io_PrintText((intptr_t)"%s:$N", i + TXT_TALENTE);
          sv_ValueBar(0xd2, w, fam.talent[i], 0x4d9);
          btn[i * 2] = d2_WinOpenPic(d2_LastWindowPtr->w - 0x2c, w, 0x519, d2_LastWindow);
          d2_Objs_ptr[btn[i * 2]].interactive = 1;
          d2_Objs_ptr[btn[i * 2]].style = 3;
          btn[i * 2 + 1] = d2_WinOpenPic(d2_LastWindowPtr->w - 0x18, w, 0x51a, d2_LastWindow);
          d2_Objs_ptr[btn[i * 2 + 1]].interactive = 1;
          d2_Objs_ptr[btn[i * 2 + 1]].style = 3;
        }
#else
        i = 0;
        w = 0x1c;
        do {
          io_PrintText((intptr_t)"%s:$N", i + TXT_TALENTE);
          sv_ValueBar(0xd2, w, fam.talent[i], 0x4d9);
          btn[i * 2] = d2_WinOpenPic(d2_LastWindowPtr->w - 0x2c,
                                     i * 0x25 + 0x1c, 0x519, d2_LastWindow);
          d2_Objs_ptr[btn[i * 2]].interactive = 1;
          d2_Objs_ptr[btn[i * 2]].style = 3;
          btn[i * 2 + 1] = d2_WinOpenPic(d2_LastWindowPtr->w - 0x18,
                                         i * 0x25 + 0x1c, 0x51a, d2_LastWindow);
          d2_Objs_ptr[btn[i * 2 + 1]].interactive = 1;
          d2_Objs_ptr[btn[i * 2 + 1]].style = 3;
          w += 0x25;
          i++;
        } while (w < 0xd5);
#endif
        io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER_TALENTE + 1);
        sv_ValueBar(0xd2, 0xec, pts, 0x4d9);
        sel = d2_GetWinObj(
            f, 1, io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER_TALENTE + 2));
        for (i = 0; i < 5; i++) {
          v = fam.talent[i];
          if (v > main_Family_gw7.talent[i]) {
            d2_Objs_ptr[btn[i * 2]].clickDisabled = 0;
            d2_Objs_ptr[btn[i * 2]].greyed = 0;
          } else {
            d2_Objs_ptr[btn[i * 2]].clickDisabled = 1;
            d2_Objs_ptr[btn[i * 2]].greyed = 1;
          }
          if (pts > 0 && (float)v < 126.0f) {
            d2_Objs_ptr[btn[i * 2 + 1]].clickDisabled = 0;
            d2_Objs_ptr[btn[i * 2 + 1]].greyed = 0;
          } else {
            d2_Objs_ptr[btn[i * 2 + 1]].clickDisabled = 1;
            d2_Objs_ptr[btn[i * 2 + 1]].greyed = 1;
          }
        }
        again = 0;
      }
      if (pts != 0)
        d2_SetObjEnabled(sel, 0);
      else
        d2_SetObjEnabled(sel, 1);
      id = d2_ClickId;
      if (id != -1) {
        if (id == D2CLICK_TEXT || dii_Last == DIK_RETURN) {
          r = 1;
          for (i = 0; i < 5; i++)
            init_PlayerProfileData.talents[i] = (unsigned char)fam.talent[i];
          switch (fam.group[4]) {
          case 0:
            init_PlayerProfileData.tool1 = 0x1c;
            break;
          case 1:
            init_PlayerProfileData.tool1 = 0x31;
            break;
          case 2:
            init_PlayerProfileData.tool1 = 4;
            break;
          case 3:
            init_PlayerProfileData.tool1 = 0x37;
            break;
          case 4:
            init_PlayerProfileData.tool1 = 0x10;
            break;
          }
          switch (fam.group[5]) {
          case 0:
            init_PlayerProfileData.tool2 = 0x1c;
            break;
          case 1:
            init_PlayerProfileData.tool2 = 0x25;
            break;
          case 2:
            init_PlayerProfileData.tool2 = 4;
            break;
          case 3:
            init_PlayerProfileData.tool2 = 0;
            break;
          case 4:
            init_PlayerProfileData.tool2 = 0x49;
            break;
          }
          main_Family_gw7 = fam;
          sv_PopRequest = 1;
        } else if (id == 1) {
          sv_PopRequest = 1;
        }
        if (id == 0x519 || id == 0x51a) {
          for (i = 0, again = 1; i < 12; i++) {
            if (d2_PointerObj == btn[i]) {
              row = i / 2;
              if (i % 2 != 0) {
                if (pts > 0) {
                  fam.talent[row] += 21.0f;
                  pts -= 21.0f;
                }
              } else if (fam.talent[row] > main_Family_gw7.talent[row]) {
                fam.talent[row] -= 21.0f;
                pts += 21.0f;
              }
            }
          }
        }
      }
    } while (sv_RunFrame(main_ChooseTalents, 0x12d6) != 0);
  }
  d2_CloseView(f);
  return r;
}
/* 0x534b30, the character model choice of the character creation: the two tables of the 0x20-byte model names (the men:
   "patrizier_MANN2", "wirt_DICKER", .. ending with ""; the women: "patrizierin_FRAU", .. ending with ""), the three buttons
   (next 0x1a, previous 0x1b, ok 0x51b, placed in 800-wide screen units scaled by d2_ScreenScale; the offset term is
   cast to float: the original multiplies both terms, which VC6 folds into one product otherwise) and the preview model of the
   current entry, put at the dummy "dummy_SPIELER" with the effect "Effekte/choose_character.esc"; the chosen name goes to
   init_PlayerProfileData.model, its id to modelId; job is the profile's job, its title group is the start index; returns 1 when ok
   was pressed (Enter), 0 when cancelled (the original counts both tables through the men table) */

int main_ChooseModel(int job) {
  int result = 0;
  CHARACTER *obj = 0;
  int shown = -1;
  char men[17][0x20] = {"patrizier_MANN2",
                        "wirt_DICKER",
                        "arbeiter_MANN",
                        "wirt3_MANN",
                        "wirt2_DICKER",
                        "buerger_MANN",
                        "buerger2_MANN",
                        "domherr_KUTTE",
                        "buerger3_DICKER",
                        "patrizier_MANN2",
                        "offizier_SOLDAT",
                        "DIEB2_KUTTE",
                        "raeubermeister_SOLDAT",
                        "Nekromant_MEISTER",
                        "zigeunermeister_MANN3",
                        "schneider3_DICKER",
                        ""};
  char women[17][0x20] = {"patrizierin_FRAU",
                          "handwerkerin3_FRAU",
                          "handwerkerin2_FRAU",
                          "handwerkerin_FRAU",
                          "magd_FRAU",
                          "buergerin3_FRAU",
                          "Bauerin_FRAU",
                          "minerin2_FRAU",
                          "buergerin2_FRAU",
                          "buergerin2_FRAU",
                          "buergerin_FRAU",
                          "arbeiterin_FRAU",
                          "minerin_FRAU",
                          "feldarbeiterin_FRAU",
                          "zigeunerin_FRAU",
                          "schneiderin3_FRAU",
                          ""};
  char cur[0x30];
  D3VECTOR4 pos; /* d3_PointToWorld writes the point and an angle after it */
  D3OBJECT *dummy;
  EVTSCRIPT *fx;
  int bnext, bprev, bok, idx, nmen, nwomen;
  char *s;

  idx = gm_TitleGroup(job);
  dummy = d3_FindObject(0, 0x100, 0, "dummy_SPIELER");
  if (dummy != 0)
    d3_PointToWorld(dummy, &dummy->pos, &pos.v);
  bnext = d2_CreatePicObj(
      (int)((float)(d2_ScreenScale * 150.0f) + d2_ScreenScale * 330.0f),
      (int)(d2_ScreenScale * 370.0f), 0x1a);
  d2_Objs_ptr[bnext].interactive = 1;
  d2_Objs_ptr[bnext].style = 3;
  bprev = d2_CreatePicObj((int)(d2_ScreenScale * 330.0f),
                          (int)(d2_ScreenScale * 370.0f), 0x1b);
  d2_Objs_ptr[bprev].interactive = 1;
  d2_Objs_ptr[bprev].style = 3;
  bok = d2_CreatePicObj(
      (int)((float)(d2_ScreenScale * 70.0f) + d2_ScreenScale * 330.0f),
      (int)((float)(d2_ScreenScale * 45.0f) + d2_ScreenScale * 370.0f), 0x51b);
  d2_Objs_ptr[bok].interactive = 1;
  d2_Objs_ptr[bok].style = 3;
  nmen = 0;
  if (men[0][0] != 0) {
    s = men[0];
    do {
      s += 0x20;
      nmen++;
    } while (*s != 0);
  }
  nwomen = 0;
  if (men[0][0] != 0) {
    s = men[0];
    do {
      s += 0x20;
      nwomen++;
    } while (*s != 0);
  }
  if (sv_RunFrame(main_ChooseModel, 0x12d6) != 0) {
    do {
      if (dm_L.rup != 0) {
        sv_PopRequest = 1;
        result = 0;
      }
      if (dii_Last == DIK_ADD || (d2_ClickId != -1 && d2_PointerObj == bnext))
        idx++;
      else if (dii_Last == DIK_SUBTRACT || (d2_ClickId != -1 && d2_PointerObj == bprev))
        idx--;
      else if (dii_Last == DIK_RETURN ||
               (d2_ClickId != -1 && d2_PointerObj == bok)) {
        sv_PopRequest = 1;
        result = 1;
      }
      if (obj != 0)
        obj->flags.bytes.lo |= 8;
      if (shown != idx) {
        fx = evt_Load("Effekte/choose_character.esc");
        if (fx != 0)
          evt_RunScriptArgs(fx, 6, (int)pos.x, (int)pos.y + 0x14, (int)pos.z,
                            0x28, 0x5a, "");
        if (obj != 0) {
          ch_AddAction(obj, 0x38, 0);
          while (sv_RunFrame(0, 0x12d6) != 0 && obj->actions != 0)
            ;
          ch_Delete(obj);
        }
        if (init_PlayerProfileData.sex == 0) {
          idx %= nmen;
          if (idx < 0)
            idx = nmen - 1;
          strcpy(cur, men[idx]);
        } else {
          idx %= nwomen;
          if (idx < 0)
            idx = nwomen - 1;
          strcpy(cur, women[idx]);
        }
        strcpy(init_PlayerProfileData.model, cur);
        init_PlayerProfileData.modelId = gm_HeadIconNumber(cur) + 0x639;
        obj = ch_Create(cur, &pos.v);
        ch_PlaceAtObject(obj, dummy);
        ch_SetVisible(obj, 0);
        obj->obj->objectFlags &= ~D3OF_SHADOWCASTER;
        obj->flags.all |= 8;
        ch_AddAction(obj, 0x38, 1);
        shown = idx;
      }
    } while (sv_RunFrame(main_ChooseModel, 0x12d6) != 0);
    if (obj != 0)
      ch_Delete(obj);
  }
  d2_RemoveObj(bprev);
  d2_RemoveObj(bnext);
  d2_RemoveObj(bok);
  return result;
}
/* 0x5359f0, the family choice of the character creation ("Menu\CHOOSECITY_HEADER" over the sky "Sky_Mittel_02"): nine template persons (0x5344f0: thief / gypsy 0 / 8, craftsmen 1 / 7, fighter 4, traders 3 / 5, priest 2 / 6) stand
   in the scene; the player clicks one for each of the four slots 0x75e180 [4] (father) and [5] (mother) (the clicked person 0x6f22e4 + 0x200 gets the slot in +0x23c and the dummy name "dummy_VATER" / "dummy_MUTTER" ..), the
   value stored in the slot is the profession group 0 .. 4; with both slots set the talent choice main_ChooseTalents and the model choice main_ChooseModel follow; returns 1 when the character was created (the dummy name table
   dn[6] of 0x30 bytes, entries 4 / 5 are the only ones used) */

int main_ChooseFamily(int unused) {
  int ret = 0;
  int redraw = 1;
  D2FADE *fade = 0;
  char dn[6][0x30] = {"dummy_GROSSVATER_VAETERLICH",
                      "dummy_GROSSMUTTER_VAETERLICH",
                      "dummy_GROSSVATER_MUETTERLICH",
                      "dummy_GROSSMUTTER_MUETTERLICH",
                      "dummy_VATER",
                      "dummy_MUTTER"};
  CHARACTER *o1, *o2, *o3, *o4, *o5, *o6, *o7, *o8, *o9, *sel;
  D3OBJECT *at;
  EVTSCRIPT *es;
  int f, run, k, v, scene;
  D3VECTOR4 camPos; /* the 4th float is unused here */
  D3VECTOR camDir;

  memset(&main_Family_gw7, 0, sizeof(main_Family_gw7));
  for (k = 0; k < 6; k++)
    main_Family_gw7.group[k] = -1;
  sv_ClearNamePlates();
  sv_ReleaseNamePlates();
  d3if_SelectScene(1, 0);
  if (d3_DefaultScene != 0 && d3_DefaultScene->events != 0 &&
      d3_DefaultScene->events[4].fn != 0)
    d3_DefaultScene->events[4].fn(d3_DefaultScene, 4,
                                  d3_DefaultScene->events[4].name, 0);
  scene = evt_LastId;
  if (d3_Terrain != 0)
    d3_Terrain->lod = 2;
  o1 = main_PlaceFamilyModel("dummy_NACHT_UND_NEBEL_MANN", "dieb_MANN2", 0);
  o2 =
      main_PlaceFamilyModel("dummy_NACHT_UND_NEBEL_FRAU", "zigeunerin_FRAU", 8);
  o3 = main_PlaceFamilyModel("dummy_HANDWERKSKUNST_MANN", "handwerker_MANN", 1);
  o4 = main_PlaceFamilyModel("dummy_HANDWERKSKUNST_FRAU", "handwerkerin2_FRAU",
                             7);
  o5 = main_PlaceFamilyModel("dummy_KAMPF_MANN", "offizier_SOLDAT", 4);
  o6 = main_PlaceFamilyModel("dummy_VERHANDELN_MANN", "buerger3_DICKER", 3);
  o7 = main_PlaceFamilyModel("dummy_VERHANDELN_FRAU", "buergerin2_FRAU", 5);
  o8 = main_PlaceFamilyModel("dummy_RHETORIK_MANN", "priester_KUTTE", 2);
  o9 = main_PlaceFamilyModel("dummy_RHETORIK_FRAU", "buergerin_FRAU", 6);
  f = d2_OpenForm(0, 0, "Menu\\CHOOSECITY_HEADER");
  d2_PlaceMainWindow(f, 1);
  k = 4;
  cm_CreateSceneSky("Sky_Mittel_02");
  d3_SetLightSet(4, 0.0f, 1.0f, 1);
  if (main_MessageBox != -1) {
    d2_CloseView(main_MessageBox);
    main_MessageBox = -1;
  }
  d2_CutsceneActive = 0;
  run = sv_RunFrame(main_ChooseFamily, 0x12d6);
  if (run != 0) {
    do {
      if (redraw) {
        /* the first parent slot still open: its prompt and the camera view on its side */
        k = 4;
        do {
          if (main_Family_gw7.group[k] == -1) {
            if (k < 6) {
              d2_SetForm(f, 0);
              io_PrintText((intptr_t)"$C");
              io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER_INFOZEILE, k + 0x1aea);
              if (k % 2 != 0) {
                camPos.x = d3_pCamera->views[4].pos.x;
                camPos.y = d3_pCamera->views[4].pos.y;
                camPos.z = d3_pCamera->views[4].pos.z;
                camDir.x = d3_pCamera->views[4].dir.x;
                camDir.y = d3_pCamera->views[4].dir.y;
                camDir.z = d3_pCamera->views[4].dir.z;
              } else {
                camPos.x = d3_pCamera->views[3].pos.x;
                camPos.y = d3_pCamera->views[3].pos.y;
                camPos.z = d3_pCamera->views[3].pos.z;
                camDir.x = d3_pCamera->views[3].dir.x;
                camDir.y = d3_pCamera->views[3].dir.y;
                camDir.z = d3_pCamera->views[3].dir.z;
              }
              d3anim_FreePath(d3_pCamera);
              d3t_CamMoving = 0;
              d3t_CamMove = 0;
              d3t_PlaceObjectV(d3_pCamera, &camPos.v, &camDir, 0x50, 8);
            }
            break;
          }
          k++;
        } while (k < 6);
        redraw = 0;
      }
      if (dm_L.rup != 0)
        sv_PopRequest = 1;
      if (ai_ClickedObject != 0 &&
          (sel = (CHARACTER *)ai_ClickedObject->owner) != 0) {
        if (sel->familySlot == -1) {
          v = 0;
          if (sel == o1 || sel == o2)
            v = 2;
          else if (sel == o6 || sel == o7)
            v = 0;
          else if (sel == o5)
            v = 3;
          else if (sel == o8 || sel == o9)
            v = 4;
          else if (sel == o3 || sel == o4)
            v = 1;
          if (k % 2 != 0) {
            if (sel != o2 && sel != o7 && sel != o9 && sel != o4)
              goto lskip;
            k = 5;
          } else {
            if (sel != o1 && sel != o6 && sel != o8 && sel != o3 && sel != o5)
              goto lskip;
            k = 4;
          }
          main_Family_gw7.group[k] = v;
          sel->familySlot = k;
          at = d3_FindObject(0, 0x100, 0, dn[k]);
          if (at != 0)
            ch_WalkToObjectTurn(sel, at);
        }
      lskip:
        redraw = 1;
      }
      if (k >= 6) {
        d2_SetForm(f, 0);
        io_PrintText((intptr_t)"$C");
        d2_SetViewEnabled(f, 0);
        d3anim_FreePath(d3_pCamera);
        d3t_CamMoving = 0;
        d3t_CamMove = 0;
        d3t_PlaceObjectV(d3_pCamera, &d3_pCamera->views[5].pos,
                         &d3_pCamera->views[5].dir, 0x50, 8);
        if (main_ChooseTalents() != 0) {
          if (lobby_ChooseProfession(0xc6) != 0 &&
              main_ChooseModel(init_PlayerProfileData.job) != 0) {
            sv_PopRequest = 1;
            ret = 1;
          }
        } else {
          sv_PopRequest = 1;
          ret = 0;
        }
        if (ret == 0)
          d2_SetViewEnabled(f, 1);
      }
      run = sv_RunFrame(main_ChooseFamily, 0x12d6);
    } while (run != 0);
    if (ret == 1) {
      fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 1);
      while ((fade->flags & 4) == 0)
        sv_RunFrame(0, 0xc6);
    }
  }
  if (o1 != 0)
    ch_Delete(o1);
  if (o2 != 0)
    ch_Delete(o2);
  if (o3 != 0)
    ch_Delete(o3);
  if (o4 != 0)
    ch_Delete(o4);
  if (o5 != 0)
    ch_Delete(o5);
  if (o6 != 0)
    ch_Delete(o6);
  if (o7 != 0)
    ch_Delete(o7);
  if (o9 != 0)
    ch_Delete(o9);
  if (o8 != 0)
    ch_Delete(o8);
  if (f != -1)
    d2_CloseView(f);
  if (scene != -1) {
    es = evt_FindById(scene);
    if (es != 0)
      evt_Stop(es);
    sv_RunFramesUntilStopped(scene);
  }
  if (d3_DefaultScene->hmap != 0) {
    d3sm_Destroy(d3_DefaultScene->hmap);
    d3_DefaultScene->hmap = 0;
  }
  cm_DestroySceneSky();
  if (d3_DefaultScene != 0 && d3_DefaultScene->events != 0 &&
      d3_DefaultScene->events[5].fn != 0)
    d3_DefaultScene->events[5].fn(d3_DefaultScene, 5,
                                  d3_DefaultScene->events[5].name, 0);
  d3anim_FreePath(d3_pCamera);
  d3t_CamMoving = 0;
  d3t_CamMove = 0;
  if (fade != 0)
    d2_ReleaseFade(fade);
  return ret;
}
#ifdef REGUILD_TARGET_tl
/* tl:0x524540, lobby.c's choose-profession window (the exe's 0x58b880): the TL keeps it here, before
   main_ChoosePlayer, the first user of "Menu\\CHOOSEPROFESSION" */
int lobby_ChooseProfession(int param) {
  int ids[22];
  int win;
  int obj;
  int ret;
  int i;
  int id;

  ret = 0;
  ids[0] = 1;
  ids[1] = 2;
  ids[2] = 3;
  ids[3] = 4;
  ids[4] = 5;
  ids[5] = 6;
  ids[6] = 7;
  ids[7] = 0xb;
  ids[8] = 0xd;
  ids[9] = 0xe;
  ids[10] = 0xf;
  win = d2_OpenForm(0, 0, "Menu\\CHOOSEPROFESSION");
  d2_CentreViewWindows(win);
  d2_SetForm(win, 0);
  io_PrintText(TXT_M0_PERSOENLICH_BERUF);
  obj = d2_CreateRadioGroup(0);
  for (i = 0; i < 0xb; i++) {
    id = d2_WinOpenPic((i % 3) * 0x60 + 100, ((i / 3) * 5 + 5) * 0x10,
                       ids[i] + 0x5a1, d2_LastWindow);
    ids[i + 0xb] = id;
    d2_Objs_ptr[id].interactive = 1;
    d2_Objs_ptr[id].style = 3;
    strcpy(d2_Objs_ptr[id].u.caption, txt_Ptrs[TXT_BERUFE_KLASSENNAME + ids[i]]);
    d2_Objs_ptr[id].u.capfont = 0x56;
    d2_RadioAdd(obj, id);
  }
  d2_ClickId = -1;
  if (sv_RunFrame(lobby_ChooseProfession, param)) {
    do {
      d2_MenuNavigate(obj);
      if (d2_ClickId != -1) {
        for (i = 0; i < 0xb; i++) {
          if (d2_PointerObj == ids[i + 0xb]) {
            init_PlayerProfileData.job = gm_TitleNumber(ids[i], GM_TITLE_FIRST_RANK);
            sv_PopRequest = 1;
            ret = 1;
            break;
          }
        }
      }
    } while (sv_RunFrame(lobby_ChooseProfession, param));
  }
  d2_RadioClear(obj);
  d2_CloseView(win);
  return ret;
}
#else
/* unlinked, removed by /OPT:REF: the first user of "Menu\CHOOSEPROFESSION" (main's string after the family
   dummies "dummy_GROSSVATER_VAETERLICH", before "Menu\CHOOSEPLAYER"; its first surviving user is
   lobby_ChooseProfession): opens the profession form centred with its heading */

int main_OpenProfessionForm(void) {
  int win;

  win = d2_OpenForm(0, 0, "Menu\\CHOOSEPROFESSION");
  d2_CentreViewWindows(win);
  d2_SetForm(win, 0);
  io_PrintText(TXT_M0_PERSOENLICH_BERUF);
  return win;
}
#endif
/* 0x5361d0, the player setup of a network game ("Menu\CHOOSEPLAYER"; mask for the frame loop 0x5309a0, flag = quit on the first escape / enter at stage 0): reads the saved values from game.INI ([Network] Name,
   Familienname, Wappen (+ 0x59a), Geschlecht, Glauben), then six stages (stage): 0 first name edit, 1 family name edit (enter = next), 2 sex (two buttons, byte 0x75e5a8), 3 faith (two buttons, byte 0x75e5a9), 4 the coat
   of arms (eight objects 0x59a .. 0x5a1 in a list; click = next), 5 done (0x75e5a4 = the chosen coat object id, 0x75e5a2 = 0x12); the character record 0x75e5a0 holds the names at +0xa (0x75e5aa) / +0x2a (0x75e5ca).
   Writes the values back to the INI file on leaving; returns 1 when finished. The two button rows are copied into four variables
   (male / female, faith0 / faith1); redraw is a char */

int main_ChoosePlayer(int mask, int flag) {
  int stage, ret, f, e1, e2, ok, list, gsel, fsel, i, cols, e;
  int row[4], male, female, faith0, faith1;
  int ent[AI_CRESTS];
  char buf[0x30], txt[0x100], redraw;

  redraw = 1;
  ret = 0;
  stage = 0;
  GetPrivateProfileStringA("Network", "Name", "Vorname",
                           init_PlayerProfileData.firstName, 0x20, ai_OptionsFileArray);
  GetPrivateProfileStringA("Network", "Familienname", "Nachname",
                           init_PlayerProfileData.familyName, 0x20, ai_OptionsFileArray);
  init_PlayerProfileData.coat =
      GetPrivateProfileIntA("Network", "Wappen", 0, ai_OptionsFileArray) + AI_CREST_PICTURE;
  init_PlayerProfileData.sex = (unsigned char)GetPrivateProfileIntA(
      "Network", "Geschlecht", 0, ai_OptionsFileArray);
  init_PlayerProfileData.faith = (unsigned char)GetPrivateProfileIntA(
      "Network", "Glauben", 0, ai_OptionsFileArray);
  f = d2_OpenForm(0, 0, "Menu\\CHOOSEPLAYER");
  d2_CentreViewWindows(f);
  io_TownDisplayName(ai_CityName, txt);
  d2_SetForm(f, 1);
  io_PrintText(TXT_M0_PERSOENLICH_VORNAME, txt);
  e1 = d2_GetWinObj(f, 1,
                    io_PrintText(TXT_M0_PERSOENLICH_VORNAME + 1,
                                 TXT_M0_PERSOENLICH_VORNAME_SUB0));
  d2_SetForm(f, 2);
  e2 = d2_GetWinObj(f, 2,
                    io_PrintText(TXT_M0_PERSOENLICH_VORNAME + 2,
                                 TXT_M0_PERSOENLICH_VORNAME_SUB1));
  d2_SetForm(f, 3);
  io_PrintText(TXT_M0_PERSOENLICH_GESCHLECHT);
  sv_ButtonRow(d2_LastWindow, 0x1c, row, 2,
               txt_Ptrs[TXT_M0_PERSOENLICH_GESCHLECHT + 1],
               txt_Ptrs[TXT_M0_PERSOENLICH_GESCHLECHT + 2]);
  male = row[0];
  female = row[1];
  d2_SetForm(f, 4);
  io_PrintText(TXT_M0_PERSOENLICH_GLAUBE);
  sv_ButtonRow(d2_LastWindow, 0x1c, row, 2,
               txt_Ptrs[TXT_M0_PERSOENLICH_GLAUBE + 1],
               txt_Ptrs[TXT_M0_PERSOENLICH_GLAUBE + 2]);
  faith0 = row[0];
  faith1 = row[1];
  d2_SetForm(f, 5);
  io_PrintText(TXT_M0_PERSOENLICH_WAPPEN);
  cols = (d2_WinsTbl[d2_LastWindow].w - 0x20) / 0x30;
  list = d2_CreateRadioGroup(0);
  for (i = 0; i < AI_CRESTS; i++) {
    e = d2_WinOpenPic((i % cols) * 0x30 + 0x50, (i / cols) * 0x30 + 0x20,
                      i + AI_CREST_PICTURE, d2_LastWindow);
    ent[i] = e;
    d2_Objs_ptr[e].checkable = 1;
    d2_Objs_ptr[e].checked = 0;
    d2_Objs_ptr[e].highlighted = 0;
    d2_Objs_ptr[e].greyed = 1;
    d2_Objs_ptr[e].style = 3;
    d2_RadioAdd(list, e);
  }
  d2_SetForm(f, 6);
  ok = d2_GetWinObj(f, 6, io_PrintText(TXT_BUTTON_ZURUECK));
  d2_SetObjValue(e1, init_PlayerProfileData.firstName);
  d2_SetObjValue(e2, init_PlayerProfileData.familyName);
  for (i = 0; i < AI_CRESTS; i++) {
    if (d2_Objs_ptr[ent[i]].pic == init_PlayerProfileData.coat) {
      d2_RadioSelect(list, i);
      break;
    }
  }
  d2_SetObjMax(e1, 0xc);
  d2_SetObjMax(e2, 0xc);
  gsel = d2_CreateRadioGroup(2, male, female);
  d2_RadioSelect(gsel, init_PlayerProfileData.sex);
  fsel = d2_CreateRadioGroup(2, faith0, faith1);
  d2_RadioSelect(fsel, init_PlayerProfileData.faith);
  d2_ClearInput();
  dii_Last = 0;
  do {
    if (dm_L.rup != 0 || (d2_ClickId != -1 && d2_PointerObj == ok) ||
        dii_Last == DIK_ESCAPE) {
      if (stage == 0 && flag == 0)
        sv_PopRequest = 1;
      else {
        stage--;
        redraw = 1;
      }
    }
    if (redraw) {
      for (i = 0; i < 5; i++) {
        e = d2_GetWinObj(f, 0, i);
        if (i <= stage)
          d2_EnableObject(e, 1);
        else
          d2_EnableObject(e, 0);
      }
      if (stage == 0)
        d2_FocusInput(e1);
      else if (stage == 1)
        d2_FocusInput(e2);
      redraw = 0;
    }
    if (stage == 0) {
      if (dii_Last == DIK_RETURN) {
        strcpy(init_PlayerProfileData.firstName, (char *)d2_GetObjValue(e1));
        stage = 1;
        dii_Last = 0;
        redraw = 1;
      }
    } else if (stage == 1) {
      if (dii_Last == DIK_RETURN) {
        strcpy(init_PlayerProfileData.familyName, (char *)d2_GetObjValue(e2));
        stage = 2;
        redraw = 1;
        dii_Last = 0;
      }
    } else if (stage == 2) {
      d2_MenuNavigate(gsel);
      if (d2_ClickId != -1) {
        if (d2_PointerObj == male) {
          init_PlayerProfileData.sex = 0;
          stage = 3;
          redraw = 1;
        } else if (d2_PointerObj == female) {
          init_PlayerProfileData.sex = 1;
          stage = 3;
          redraw = 1;
        }
      }
    } else if (stage == 3) {
      d2_MenuNavigate(fsel);
      if (d2_ClickId != -1) {
        if (d2_PointerObj == faith1) {
          init_PlayerProfileData.faith = 1;
          stage = 4;
          redraw = 1;
        } else if (d2_PointerObj == faith0) {
          init_PlayerProfileData.faith = 0;
          stage = 4;
          redraw = 1;
        }
      }
    } else if (stage == 4) {
      d2_MenuNavigate(list);
      if (dii_Last == DIK_RETURN) {
        stage = 5;
        redraw = 1;
      }
      if (d2_ClickId >= AI_CREST_PICTURE && d2_ClickId < AI_CREST_PICTURE + AI_CRESTS) {
        for (i = 0; i < AI_CRESTS; i++) {
          if (&d2_Objs_ptr[ent[i]] != d2_ClickObj) {
            d2_Objs_ptr[ent[i]].checked = 0;
            d2_Objs_ptr[ent[i]].highlighted = 0;
            d2_Objs_ptr[ent[i]].greyed = 1;
          }
        }
        stage++;
      }
    } else if (stage == 5) {
      init_PlayerProfileData.tool1 = 0;
      init_PlayerProfileData.tool2 = 0;
      init_PlayerProfileData.status = 0x12;
      init_PlayerProfileData.coat =
          d2_Objs_ptr[d2_arRadios[list].objs[d2_arRadios[list].sel]].pic;
      /* both arms are 1 in the original too (as in lobby's twin): it keeps the test of
         ai_MissionMode and the load of flag and then stores 1 either way */
      if (ai_MissionMode == -1 || flag)
        ret = 1;
      else
        ret = 1;
      sv_PopRequest = 1;
    }
  } while (sv_RunFrame(main_ChoosePlayer, mask) != 0);
  d2_RadioClear(gsel);
  d2_RadioClear(fsel);
  d2_RadioClear(list);
  d2_CloseView(f);
  WritePrivateProfileStringA("Network", "Name", init_PlayerProfileData.firstName,
                             ai_OptionsFileArray);
  WritePrivateProfileStringA("Network", "Familienname",
                             init_PlayerProfileData.familyName, ai_OptionsFileArray);
  itoa(init_PlayerProfileData.coat - AI_CREST_PICTURE, buf, 10);
  WritePrivateProfileStringA("Network", "Wappen", buf, ai_OptionsFileArray);
  itoa(init_PlayerProfileData.sex, buf, 10);
  WritePrivateProfileStringA("Network", "Geschlecht", buf, ai_OptionsFileArray);
  itoa(init_PlayerProfileData.faith, buf, 10);
  WritePrivateProfileStringA("Network", "Glauben", buf, ai_OptionsFileArray);
  return ret;
}

int main_CharacterIntro(int unused);

/* 0x536980, the history choice of the new game ("Menu\CHOOSEHISTORY": the texts 0x1ac0 ..; three or four buttons by 0x5190a0: the level 0x4b1f90 (1 / 2 / 0), the group value 0x6f365c from 0x6f0724 shown by 0x46c630), then the
   start menu pages: 0x4b4040 (the history choice, hist), 0x5361d0 (the player setup, cb mask 0xc6), the character creation 0x536d80 / 0x5359f0 (1 = continue with the family choice, 0 = quick start with the model
   "patrizier_MANN2" (0x75e628 = index + 0x639), -1 = back) and the scripted start menu pages "Startmenu/B_Persoenliches.esc" / "Startmenu/A_Stadtwahl.esc" (0x4e2bf0 / 0x4e2c70, 0x760638 = 0x12d6); returns
   non-zero when the character was created, sets the mode flag ai_GameFlags |= GAME_SINGLE then (else clears it). The quick start copies the
   talents of the job's record: gm_GetJobTalents returns a 6-byte record by value in the original (hidden pointer, eax), the call here
   passes the buffer by hand.
   @original the two labels (lagain: one shared again = 1, lback2: one shared back = 1) keep the reference counts of
   again / ret / grp as the original's register assignment needs them (ret ebp, again ebx, grp esi; margins of 2
   points, tools/c2dag/c2trace.py): any goto-free spelling tried changes the assignment */
int main_ChooseHistory(void) {
  int again, back, ret, f, b0, b1, b2, grp, hist, h, r;
  JOBTALENTS rec;

  ret = 0;
  again = 0;
  b1 = -1;
  hist = 0xff;
  back = 0;
  f = d2_OpenForm(0, 0, "Menu\\CHOOSEHISTORY");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 0);
  if (ls_GetLanguage() != 0) {
    h = io_PrintText(TXT_M0_HISTORIE, TXT_M0_HISTORIE_MODUS,
                     TXT_M0_HISTORIE_MODUS + 2, TXT_M0_HISTORIE_MODUS,
                     TXT_M0_HISTORIE_MODUS + 2, 1);
    b0 = d2_GetWinObj(f, 0, h);
    b2 = d2_GetWinObj(f, 0, h + 1);
    grp = d2_CreateRadioGroup(3, b0, b2, d2_GetWinObj(f, 0, h + 2));
  } else {
    h = io_PrintText(TXT_M0_HISTORIE, TXT_M0_HISTORIE_MODUS,
                     TXT_M0_HISTORIE_MODUS + 1, TXT_M0_HISTORIE_MODUS + 2,
                     TXT_M0_HISTORIE_MODUS, TXT_M0_HISTORIE_MODUS + 1,
                     TXT_M0_HISTORIE_MODUS + 2, 1);
    b0 = d2_GetWinObj(f, 0, h);
    b1 = d2_GetWinObj(f, 0, h + 1);
    b2 = d2_GetWinObj(f, 0, h + 2);
    grp = d2_CreateRadioGroup(4, b0, b1, b2, d2_GetWinObj(f, 0, h + 3));
  }
  if (ai_OptionHistorie == 0)
    d2_RadioSelect(grp, 2);
  else if (ai_OptionHistorie == 1)
    d2_RadioSelect(grp, 0);
  else if (ai_OptionHistorie == 2)
    d2_RadioSelect(grp, 1);
  {
    while (sv_RunFrame(main_ChooseHistory, 0xc6) != 0) {
      d2_MenuNavigate(grp);
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE)
        sv_PopRequest = 1;
      if (d2_ClickId != D2CLICK_TEXT && dii_Last != DIK_RETURN && !again && !back) {
        if (d2_ClickId == 1)
          sv_PopRequest = 1;
        continue;
      }
      if (!back) {
        if (d2_PointerObj == b0)
          hst_SetTextsOn(1);
        else if (d2_PointerObj == b1)
          hst_SetTextsOn(2);
        else if (d2_PointerObj == b2 || dii_Last == DIK_RETURN)
          hst_SetTextsOn(0);
        ai_OptionHistorie = hst_TextsOn;
        if (ai_OptionHistorie == 0)
          d2_RadioSelect(grp, 2);
        else if (ai_OptionHistorie == 1)
          d2_RadioSelect(grp, 0);
        else if (ai_OptionHistorie == 2)
          d2_RadioSelect(grp, 1);
        d2_SetViewEnabled(f, 0);
        hist = ai_ChooseMission();
        d2_SetViewEnabled(f, 1);
      }
      d2_SetViewEnabled(f, 0);
      again = 0;
      if (hist != 0xff || back) {
        init_PlayerProfileData.mission = hist;
        if (!back) {
          sv_FrameMask = 0x12d6;
          cm_WaitEvent(cm_StartScript("Startmenu/B_Persoenliches.esc"));
        }
        back = 0;
        ret = main_ChoosePlayer(0xc6, 0);
        if (ret == 0) {
          sv_FrameMask = 0x12d6;
          cm_WaitEvent(cm_StartScript("Startmenu/A_Stadtwahl.esc"));
          goto lagain;
        } else {
          r = main_CharacterIntro(0);
          if (r == 1) {
            d2_CutsceneActive = 1;
            main_MessageBox = sv_OpenMessageBox(
                (intptr_t)txt_Ptrs[TXT_M0_PERSOENLICH_CHARAKTER_WARTEN], 0);
            if (main_ChooseFamily(0) == 0) {
              d3if_SelectScene(D3_DEFAULT_SCENE, 0);
              goto lback2;
            }
            ret = 1;
            sv_PopRequest = 1;
          } else if (r == 0) {
            if (lobby_ChooseProfession(0xc6) != 0) {
              rec = gm_GetJobTalents(init_PlayerProfileData.job);
              memcpy(init_PlayerProfileData.talents, rec.skills, 5);
              init_PlayerProfileData.modelId =
                  gm_HeadIconNumber("patrizier_MANN2") + 0x639;
              ret = 1;
              sv_PopRequest = 1;
            } else {
              d3if_SelectScene(D3_DEFAULT_SCENE, 0);
              ret = 0;
            lagain:
              again = 1;
            }
          } else if (r == -1) {
            ret = 0;
          lback2:
            back = 1;
          }
        }
      }
      d2_SetViewEnabled(f, 1);
    }
  }
  d2_RadioClear(grp);
  d2_CloseView(f);
  if (ret != 0)
    ai_GameFlags |= GAME_SINGLE;
  else
    ai_GameFlags = 0;
  return ret;
}
/* unlinked, removed by /OPT:REF: the first user of "%ia[%s]", "sonstiges\wimpel_STADTTURM.baf", "sp_STADTTURM",
   "dummy_Kartentisch_RECHTS_UNTEN", "sonstiges\STADTPUNKT_ANM_K.baf" and "sp_STADTPUNKT_K" (main's strings after
   "Startmenu/B_Persoenliches.esc", before "menu\choosecharacter_intro"; their first surviving users are
   main_ChooseCity, lc's map table and city points, lcamt's option lines): the city of the map table at pos, its
   point and its tower, the tower moved to the table's corner, and a button with its name in the form win */

int main_ShowTableCity(int win, D3VECTOR *pos, char *name) {
  D3VECTOR rot;
  D3OBJECT *o;

  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  o = d3_CreateObject(0, pos, &rot, "sp_STADTPUNKT_K");
  d3t_PlayAnim(o, "sonstiges\\STADTPUNKT_ANM_K.baf", 1);
  o = d3_FindObject(0, 0x100, 0, "dummy_Kartentisch_RECHTS_UNTEN");
  if (o != 0)
    d3_PointToWorld(o, &o->pos, pos);
  o = d3_CreateObject(0, pos, &rot, "sp_STADTTURM");
  o->objectFlags |= D3OF_SHADOWCASTER;
  d3t_PlayAnim(o, "sonstiges\\wimpel_STADTTURM.baf", 1);
  return d2_GetWinObj(win, 0, io_PrintText((intptr_t)"%ia[%s]", name));
}
#ifdef REGUILD_TARGET_tl
/* tl:0x5252c0, ai_CreateCityPoint as the TL has it (247 B): in main's code between main_ChooseHistory and
   main_CharacterIntro (the exe's is lc's, 0x59a2c0); the TL's ai_MapTableScreen (tl:0x588423) and main_ChooseCity
   call it here. As lc's but without relighting the object (the hardware lights) */
D3OBJECT *ai_CreateCityPoint(char *city) {
  char upper[0x100];
  char name[0x100];
  D3VECTOR4 v = {0, 0, 0, 0};
  D3OBJECT *obj;

  strcpy(upper, city);
  strupr(upper);
  sprintf(name, "dummy_%s", upper);
  obj = d3_FindObject(0, 0x140, 0, name);
  if (obj == 0)
    return 0;
  d3_PointToWorld(obj, &obj->pos, &v.v);
  obj = d3_CreateObject(0, &v.v, &d3_Origin.v, "sp_STADTPUNKT_K");
  obj->kind = 4;
  obj->mask = 1;
  obj->objectFlags |= D3OF_SHADOWCASTER;
  obj->stateFlags = (obj->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
  d3t_PlayAnim(obj, "sonstiges\\STADTPUNKT_ANM_K.baf", 1);
  return obj;
}
#endif
/* 0x536d80, the "menu\choosecharacter_intro" dialog with two buttons (texts 0x1adf .. 0x1ae1, 0x1ae0 only in a mission): returns 1 for the first button
   (create a character), -1 when cancelled, else 0 (quick start); unused: main_ChooseHistory passes 0 */

int main_CharacterIntro(int unused) {
  int r, f, t, b1, b2, g;

  r = 0;
  f = d2_OpenForm(0, 0, "menu\\choosecharacter_intro");
  d2_CentreViewWindows(f);
  io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER);
  if (ai_MissionMode != -1)
    io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER + 1);
  t = io_PrintText(TXT_M0_PERSOENLICH_CHARAKTER + 2);
  b1 = d2_GetWinObj(f, 0, t);
  b2 = d2_GetWinObj(f, 0, t + 1);
  g = d2_CreateRadioGroup(2, b1, b2);
  if (sv_RunFrame(main_CharacterIntro, 0xc6) != 0) {
    do {
      d2_MenuNavigate(g);
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE) {
        r = -1;
        sv_PopRequest = 1;
      }
      if (d2_ClickId == D2CLICK_TEXT || dii_Last == DIK_RETURN) {
        r = 1;
        sv_PopRequest = 1;
      } else if (d2_ClickId == 1)
        sv_PopRequest = 1;
    } while (sv_RunFrame(main_CharacterIntro, 0xc6) != 0);
  }
  d2_RadioClear(g);
  d2_CloseView(f);
  return r;
}
/* 0x536e80, the difficulty choice (the same form, five buttons from the text 0x1abf and a sixth one: the chosen level 0 .. 4 goes to
   ai_Difficulty and back to the option byte ai_GamePanel.byte[2]); returns 1 when confirmed */

int main_ChooseDifficulty(void) {
  int r, f, t, b0, b1, b2, b3, b4, g;

  r = 0;
  f = d2_OpenForm(0, 0, "menu\\choosecharacter_intro");
  d2_CentreViewWindows(f);
  ai_Difficulty = ai_GamePanel.byte[2];
  t = io_PrintText(TXT_M0_DIFFICULTY);
  b0 = d2_GetWinObj(f, 0, t);
  b1 = d2_GetWinObj(f, 0, t + 1);
  b2 = d2_GetWinObj(f, 0, t + 2);
  b3 = d2_GetWinObj(f, 0, t + 3);
  b4 = d2_GetWinObj(f, 0, t + 4);
  g = d2_CreateRadioGroup(6, b0, b1, b2, b3, b4, d2_GetWinObj(f, 0, t + 5));
  d2_RadioSelect(g, ai_Difficulty);
  if (sv_RunFrame(main_ChooseDifficulty, 0xc6) != 0) {
    do {
      d2_MenuNavigate(g);
      if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE) {
        r = 0;
        sv_PopRequest = 1;
      }
      if (d2_ClickId == D2CLICK_TEXT || dii_Last == DIK_RETURN) {
        if (d2_PointerObj == b0)
          ai_Difficulty = 0;
        else if (d2_PointerObj == b1)
          ai_Difficulty = 1;
        else if (d2_PointerObj == b2)
          ai_Difficulty = 2;
        else if (d2_PointerObj == b3)
          ai_Difficulty = 3;
        else if (d2_PointerObj == b4)
          ai_Difficulty = 4;
        r = 1;
        sv_PopRequest = 1;
      } else if (d2_ClickId == 1)
        sv_PopRequest = 1;
    } while (sv_RunFrame(main_ChooseDifficulty, 0xc6) != 0);
  }
  ai_GamePanel.byte[2] = (unsigned char)ai_Difficulty;
  d2_RadioClear(g);
  d2_CloseView(f);
  return r;
}
/* 0x537040, the opponent selection ("menu\choose_opponents"): n rows (d2_WinOpenSlider list boxes "<name> <letter>", txt_Ptrs[TXT_OPPONENTS_SLIDER ..]) with the entries of ai_Rivals, the ok button (text 0x7d); the chosen entries are stored back
   in 0x75e160; the row height is 10.0f / n * 24.0f, the rows centred in the window (row i at top + i * h). Q7: d2.h declares d2_SetObjValue() without parameters */

void main_ChooseOpponents(int n) {
  int f, h, top, i, ok;
  int ids[16];
  char buf[256];

  f = d2_OpenForm(0, 0, "menu\\choose_opponents");
  d2_CentreViewWindows(f);
  d2_SetForm(f, 0);
  sv_FitForm(d2_LastWindow);
  d2_SetForm(f, 1);
  io_PrintText(TXT_OPPONENTS_TITLE);
  d2_SetForm(f, 3);
  h = (int)(10.0f / n * 24.0f);
  top = (d2_LastWindowPtr->h - h * n) / 2 + 0xe;
  for (i = 0; i < n; i++) {
    sprintf(buf, "%s %c", txt_Ptrs[TXT_OPPONENTS_SLIDER], i + 'A');
    ids[i] = d2_WinOpenSlider(0x80, top + i * h, 200, 0, 100, 0x7b, 0x802,
                              d2_LastWindow);
    d2_SetObjValue(ids[i], 0, 4, ai_Rivals[i]);
    d2_SetSliderFlags(ids[i], 0x82);
    d2_SetLabel(ids[i], buf);
    d2_SetList(
        ids[i], 5, txt_Ptrs[TXT_OPPONENTS_SLIDER + 1],
        txt_Ptrs[TXT_OPPONENTS_SLIDER + 2], txt_Ptrs[TXT_OPPONENTS_SLIDER + 3],
        txt_Ptrs[TXT_OPPONENTS_SLIDER + 4], txt_Ptrs[TXT_OPPONENTS_SLIDER + 5]);
  }
  d2_SetForm(f, 2);
  ok = d2_GetWinObj(f, 2, io_PrintText(TXT_BUTTON_WEITER));
  while (sv_RunFrame(main_ChooseOpponents, 0xc6) != 0) {
    if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE ||
        (d2_ClickId == D2CLICK_TEXT && d2_PointerObj == ok))
      sv_PopRequest = 1;
  }
  for (i = 0; i < n; i++)
    ai_Rivals[i] = d2_GetObjValue(ids[i]);
  d2_CloseView(f);
}
/* 0x537230, the player setup / city choice of a new game ("Menu\CHOOSECITY", the start menu page "Startmenu/A_Stadtwahl.esc"; host = 1 for a network host (the list of ".NET" files, else ".CTY"): lists the city files
   "gamedata/cities/*" (0x5d33b0: up to 64 records of 0x210 bytes, the path at +0x109), reads each header (0x51cee0, an LSHDR: +5 the name, from which the city point is created (ai_CreateCityPoint, its dummy "dummy_<NAME>"), +0x30 slotByte the player limit; diff[i] = limit - players (0x62489c)),
   creates the name object of the city (0x59a2c0 "stadt_<name>", the text plate 0x52e1c0 from the table 0x143a1c0 by the key "_STADTAUSWAHL_<NAME>_INFO+0" (0x42e770)), puts the city tower "sp_STADTTURM" (0x446e10,
   "sonstiges\wimpel_STADTTURM.baf") over the picked city (the pick object 0x448630 with a name starting with "stadt_" selects: sel; the default is the object of the 5th city) and shows its description
   ("_STADTAUSWAHL_<NAME>_BESCHR+0"); the buttons: ok (or enter / 0x1c) goes on to main_ChooseDifficulty and main_ChooseHistory (host: ends at once), the second button opens the opponent
   selection main_ChooseOpponents (diff of the picked city); returns 1 when a game was set up (the second parameter is the host flag, the first unused) */

int main_ChooseCity(int unused, int host) {
  int ret, cap, n, i, k, f1, f2, ok, opp, out[2];
  VFSFILE *f;
  D3OBJECT *tower, *last, *sel, *h;
  D3OBJECT *cityobj[64];
  int diff[64];
  FILEREC recs[64];
  char name[0x40], objName[0x100];
  LSHDR hdr;
  char *s, *d;
  char c;

  ret = 0;
  tower = 0;
  last = 0;
  cap = -1;
  sv_ClearNamePlates();
  sv_ReleaseNamePlates();
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3_SetObjectPos(d3_pCamera, &d3_pCamera->savedPos);
  d3_SetObjectRot(d3_pCamera, &d3_pCamera->savedRot);
  d3_SetLightSet(0, 0.0f, 1.0f, 0);
  if (host == 0)
    n = ai_ListFiles(main_CitiesDir, ".CTY", recs);
  else
    n = ai_ListFiles(main_CitiesDir, ".NET", recs);
  for (i = 0; i < n; i++) {
    f = vfs_Tfopen(recs[i].path, "rb", vfs_Root);
    if (f == 0)
      return 0;
    if (ls_ReadSaveHeader(f, &hdr) == 0) {
      vfs_fclose(f);
      return 0;
    }
    vfs_fclose(f);
    diff[i] = (signed char)hdr.playerByte - (ai_NumPlayersW & 0xff);
    h = ai_CreateCityPoint(hdr.player);
    cityobj[i] = h;
    if (h != 0) {
      char key[0x100];

      sprintf(key, "_STADTAUSWAHL_%s_INFO+0", hdr.player);
      strupr(key);
      k = txt_FindKey(key);
      if (k != -1)
        strcpy(name, txt_Ptrs[k]);
      else
        strcpy(name, hdr.player);
      sprintf(objName, "stadt_%s", hdr.player);
      strcpy(h->name, objName);
      sv_RegisterNamePlate(objName, name, 0);
    }
  }
  sel = cityobj[4];
  if (sel != 0) {
    D3VECTOR4 pos;
    D3VECTOR rot;

    pos.x = sel->pos.x;
    pos.y = sel->pos.y;
    pos.w = 0;
    rot.x = 0;
    rot.y = 0;
    rot.z = 0;
    pos.z = sel->pos.z;
    tower = d3_CreateObject(0, &pos.v, &rot, "sp_STADTTURM");
    tower->objectFlags |= D3OF_SHADOWCASTER;
    tower->stateFlags = (tower->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
    d3_RelightObject(tower);
    d3t_PlayAnim(tower, "sonstiges\\wimpel_STADTTURM.baf", 1);
  }
  d3if_Show(sel, 0);
  sv_FrameMask = 0x12d6;
  cm_DialogFrameFlags = 0x12d6;
  cm_WaitEvent(cm_StartScript("Startmenu/A_Stadtwahl.esc"));
  f1 = d2_OpenForm(0, 0, "Menu\\CHOOSECITY_HEADER");
  d2_PlaceMainWindow(f1, 3);
  d2_PlaceViewWindows(f1, 1);
  d2_SetForm(f1, 0);
  io_PrintText(TXT_M0_STADT);
  d3_SetViewport((float)d2_ScreenWidth, (float)d2_ScreenHVar, 0.0f, 0.0f, d3_fZNear, d3_flFarZ, d3_ScaleXVal,
                 d2_ScreenWidth, d2_ScreenHVar);
  f2 = d2_OpenForm(0, 0, "Menu\\CHOOSECITY");
  d2_PlaceMainWindow(f2, 3);
  d2_PlaceViewWindows(f2, 1);
  d2_SetForm(f2, 2);
  sv_ButtonRow(d2_LastWindow, 0, out, 2, txt_Ptrs[TXT_OPPONENTS_BUTTONS],
               txt_Ptrs[TXT_OPPONENTS_BUTTONS + 1]);
  ok = out[0];
  opp = out[1];
  if (sv_RunFrame(main_ChooseCity, 0x10d6) != 0) {
    do {
      ai_ClickedObject = 0;
      h = d3if_Pick((float)dm_L.x, (float)dm_L.y, 0x60, 1);
      ai_PickedObject = h;
      if (dm_L.lup != 0) {
        ai_ClickedObject = h;
      } else if (dm_L.rup != 0 || dii_Last == DIK_ESCAPE) {
        sv_PopRequest = 1;
      }
      if (ai_ClickedObject != 0 &&
          strncmp(ai_ClickedObject->name, "stadt_", 6) == 0)
        sel = ai_ClickedObject;
      if (sel != last) {
        D3VECTOR4 pos;
        D3VECTOR rot;

        pos.x = 0;
        pos.y = 0;
        pos.z = 0;
        pos.w = 0;
        rot.x = 0;
        rot.y = 0;
        rot.z = 0;
        d2_SetForm(f2, 1);
        io_PrintText((intptr_t)"$C");
        pos.x = pos.x + sel->pos.x;
        pos.y = pos.y + sel->pos.y;
        pos.z = pos.z + sel->pos.z;
        d3t_PlaceObjectV(tower, &pos.v, &rot, 0x28, 0x20);
        for (i = 0; i < n; i++) {
          if (sel == cityobj[i]) {
            if (cityobj[i] != 0) {
              char key[0x100];

              strcpy(ai_CityName, sel->name + 6);
              sprintf(key, "_STADTAUSWAHL_%s_BESCHR+0", ai_CityName);
              strupr(key);
              k = txt_FindKey(key);
              if (k != -1) {
                d2_SetForm(f2, 1);
                io_PrintText(k);
                io_PrintText((intptr_t)"$A");
                io_PrintText(k + 1);
              }
              d3if_Show(sel, 0);
              cap = diff[i];
            }
          } else if (cityobj[i] != 0) {
            d3if_Show(cityobj[i], 1);
          }
        }
        last = sel;
      }
      if (d2_ClickId == D2CLICK_TEXT && d2_PointerObj == opp) {
        d2_SetViewEnabled(f2, 0);
        d2_SetViewEnabled(f1, 0);
        main_ChooseOpponents(cap);
        d2_SetViewEnabled(f2, 1);
        d2_SetViewEnabled(f1, 1);
      }
      if ((d2_ClickId == D2CLICK_TEXT && d2_PointerObj == ok) || dii_Last == DIK_RETURN) {
        d2_SetViewEnabled(f2, 0);
        d2_SetViewEnabled(f1, 0);
        if (host != 0) {
          sv_PopRequest = 1;
          ret = 1;
        } else {
          if (main_ChooseDifficulty() != 0 && main_ChooseHistory() != 0) {
            sv_PopRequest = 1;
            ret = 1;
            d2_SetViewEnabled(f2, 1);
          }
          d2_SetViewEnabled(f2, 1);
          d2_SetViewEnabled(f1, 1);
        }
      }
    } while (sv_RunFrame(main_ChooseCity, 0x10d6) != 0);
  }
  if (f2 != -1)
    d2_CloseView(f2);
  if (f1 != -1)
    d2_CloseView(f1);
  if (tower != 0) {
    d3t_ReleaseObjectTexture(tower, "wimpel_STADTTURM");
    d3if_Delete(tower);
  }
  for (i = 0; i < n; i++) {
    if (cityobj[i] != 0)
      d3if_Delete(cityobj[i]);
  }
  return ret;
}
/* 0x537930, starts a new single player game: the player count 1 (0x62489c) and the player setup 0x537230 (1, 0); returns 1 when done, else the start screen is rebuilt */

int main_NewSinglePlayerGame(void) {
  int r;

  ai_GameFlags = 0;
  d2_SetPointerSprite(0, 0);
  ai_NumPlayers = 1;
  r = main_ChooseCity(1, 0);
  if (r == 0) {
    d2_ClearSurface(d2_ScreenSurf);
    d2_ShowPicture(0x797);
  }
  return r;
}
/* 0x537980, the loading screen: the form "Misc\Loading_game" (or "Misc\Loading_net" for a network game, 0x6f23f8 & 4), a progress bar (0x46a960), the music / sound hook 0x42e970 (0x44ee40, 7) */

void main_LoadingScreen(void) {
  short s;
  int id;

  d2_CutsceneActive = 1;
  d2_ClearScreen();
  sv_SetScreenCenter(0x24087);
  s = (short)util_Random(2);
  d2_ShowPicture(((s != 1) ? 3 : 0) + 0x78e);
  d2_rRectDirty.left = -1;
  d2_rRectDirty.right = -1;
  d2_rRectDirty.top = -1;
  d2_rRectDirty.bottom = -1;
  d3_SetViewport((float)d2_ScreenWidth, (float)d2_ScreenHVar, 0.0f, 0.0f, d3_fZNear,
                 d3_flFarZ, d3_ScaleXVal, d2_ScreenWidth, d2_ScreenHVar);
  if (ai_GameFlags & GAME_NETWORK)
    id = d2_OpenForm(0, 0, "Misc\\Loading_net");
  else
    id = d2_OpenForm(0, 0, "Misc\\Loading_game");
  init_StatusForm = id;
  d2_MoveObj(0, d2_ScreenHVar - d2_WinsTbl[d2_Views_jzo5[id].wins[0]].h - 0x30,
             d2_WinsTbl[d2_Views_jzo5[id].wins[0]].parent);
  d2_PlaceWindow(d2_Views_jzo5[init_StatusForm].wins[0], 1);
  d2_SetForm(init_StatusForm, 1);
  d2_WinOpenSlider(0, 0, 0x246, 0, 0x246, 0x83, 0x42, d2_LastWindow);
  d2_DrawAll();
  tb_OpenFunction(main_Nothing, 7);
}
/* 0x537af0, sets the loading progress bar to pct percent (the bar 0x246 wide) */

void main_SetLoadProgress(int unused, int pct) {
  int b;

  if (init_StatusForm != -1) {
    d2_SetForm(init_StatusForm, 0);
    d2_SetForm(init_StatusForm, 1);
    b = d2_GetWinObj(init_StatusForm, 1, 0);
    d2_SetObjValue(b, 0, 0x246, (pct * 0x246) / 100);
    d2_DrawAll();
  }
}
/* 0x537b60, the scene load's progress callback (kind, cur, total): kind 0 sets the bar to 10 + cur * 70 / (2 * total) percent, kind 1 to 45 + cur * 70 / (2 * total) (only
   when it differs from the last value main_LastLoadProgress) */

void main_LoadProgressCallback(int kind, int cur, int total) {
  int v;

  if (kind == 0) {
    main_SetLoadProgress(0, cur * 70 / (total * 2) + 10);
  } else if (kind == 1) {
    v = cur * 70 / (total * 2) + 0x2d;
    if (v != main_LastLoadProgress) {
      main_LastLoadProgress = v;
      main_SetLoadProgress(0, v);
    }
  }
}
/* 0x537be0, closes the loading screen: fades to black (0x4767d0 "BLACK" 0x1e), runs the frame loop until the fade ends, frees the form 0x75df00 and clears the busy flag 0x6ed9d4 */

void main_CloseLoadingScreen(void) {
  D2FADE *fade;
  unsigned mask;

  mask = 0x24087;
  /* the port's GAME_SOLO: single player's mask on its in-process session too; a network game whose connection failed
     (its "no server" end) has none */
  if (NET_OFFLINE() || GAME_SOLO())
    mask = 0x24086;
  tb_CloseFunction(main_Nothing);
  fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x1e, 1);
  while ((fade->flags & 4) == 0)
    sv_RunFrame(0, mask);
  d2_CloseView(init_StatusForm);
#ifdef REGUILD_TARGET_tl
  d2_HidePicture(); /* tl: the background picture (d2.c) */
#else
  main_Nothing();
#endif
  d2_ClearSurface(d2_ScreenSurf);
  d2_CutsceneActive = 0;
  d2_ReleaseFade(fade);
}

/* 0x537c70, "main_PreloadSound": reads the sound definition file f (lines "#include "<bank>"", comments "//") and loads each named sound bank (0x426950, or the language bank 0x4c2830 when the path starts with
   "sprache\") into the table 0x75df20 (0x80 slots); returns 1 when done, 0 on errors (a message box "main_PreloadSound(): Could not open sound-definition!") */
int main_PreloadSound(char *f) {
  struct SBBANK **slot;
  int *line;
  FILE *fp;
  char *q, *inc;
  char buf[0x100];
  int i;

  memset(main_SoundBanksArray, 0, sizeof(main_SoundBanksArray));
  fp = fopen(f, "rt");
  if (fp == 0) {
    MessageBoxA(0, "main_PreloadSound(): Could not open sound-definition!",
                "Error", 0x30);
    return 0;
  }
  slot = main_SoundBanksArray;
  do {
    memset(buf, 0, 0x100);
    fgets(buf, 0x100, fp);
    if (strstr(buf, "//") == 0 && (inc = strstr(buf, "#include")) != 0) {
      q = strchr(inc, 0x22);
      if (q == 0)
        return 0;
      q++;
      inc = strchr(q, 0x22);
      if (inc == 0)
        return 0;
      *inc = 0;
      if (strnicmp(q, "sprache\\", 8) == 0) {
        q = strchr(q, 0x5c);
        *slot = snd_LoadVoiceBank(q + 1, 0);
      } else
        *slot = sb_LoadSampleBank(q, 0);
      slot++;
      if ((intptr_t)slot > (intptr_t)&main_SoundBanksArray[0x80])
        return 0;
    }
    if (feof(fp)) {
      fclose(fp);
      return 1;
    }
  } while (1);
}
/* 0x537db0, frees the preloaded sound banks (0x426ba0) of the table 0x75df20 */

void main_FreeSoundBanks(void) {
  struct SBBANK **p;

  p = main_SoundBanksArray;
  do {
    if (*p != 0)
      sb_UnloadSampleBank(*p);
    p++;
  } while ((intptr_t)p < (intptr_t)&main_SoundBanksArray[0x80]);
}
/* 0x537de0, "start of a game": resets the global state (0x6f2358 = 1, 0x6f2598 = 1 the round number, the day 0x770ae0 = 2, the quit flags 0x6f259c / 0x6f25a0 / 0x6f25ad), registers the tick callback 0x5315c0
   (0x42e970 (cb, 0x47) / 0x42ea10), starts the sound banks (natur\regen, wind, blitzunddonner, objekte\buecher, TuerenUndRaeume, Transporter, Lebewesen\schritte) when the sound is on, and
   clears the selection (0x6f2308 .. 0x75ec60) before starting the modules (0x4bb810 anm, 0x50d460, 0x4e5770 ..) */

void main_StartGame(void) {
  he_InitEvents();
  sv_ScreenDirty = 1;
  main_Round = 1;
  ai_Time_rec.year = 2;
  ai_GameOver = 0;
  ai_LeaveGame = 0;
  main_GameEnded = 0;
  cm_SpeedLevel = 2;
  sv_SetClockOff(1);
  /* the port's: a loaded game takes its tick from the save (ls.c) */
  tb_GameTicks = 0;
  sv_ResetTickKey();
  he_AgeCarryRecs();
  gv_ClearCrimes();
  ord_ResetStatistics();
  main_BookObject = d3io_LoadObjectRef("Buch", "Buch");
  if (snd_SfxEnabled != 0) {
    snd_Bank = sb_LoadSampleBank("natur\\regen.sbf", 0);
    main_BankWind = sb_LoadSampleBank("natur\\wind.sbf", 0);
    snd_ThunderBank = sb_LoadSampleBank("natur\\blitzunddonner.sbf", 0);
    snd_BookBank = sb_LoadSampleBank("objekte\\buecher.sbf", 0);
    snd_RoomBank = sb_LoadSampleBank("objekte\\TuerenUndRaeume.sbf", 0);
    snd_TransportBank = sb_LoadSampleBank("objekte\\Transporter.sbf", 0);
    ch_SndLib = sb_LoadSampleBank("Lebewesen\\schritte.sbf", 1);
  }
  msx_SetFadeTime(3000);
  he_CreateEventBar();
  sv_ClearNamePlates();
  sv_ReleaseNamePlates();
  main_NoRoundFade = 0;
  sv_PickedObject = 0;
  sv_PanelShown = 0;
  ai_PlayerBuilding = 0;
  ai_FallbackBuilding = 0;
  main_Nothing();
  anm_Alloc();
  ch_Reset();
  ai_InitBookmarks();
  init_ResetSceneUniverses();
  cm_InitScenes();
}
/* 0x537f40, "end of a game": the reverse of 0x537de0: plates / hints cleared, the tick callback removed, the sound banks and the weather emitters (0x76061c / 0x760618 / the sky layers 0x760620 ..) freed, the
   modules shut down (0x4b1e40, 0x4b39f0, 0x53d590 / 0x53d9b0 / 0x53d5d0, sv's 0x5223c0, 0x503e80, 0x4fe7f0 / 0x4fe830, the objects 0x1468ae0 ..), and the selection state cleared */

void main_EndGame(void) {
  int i;

  sv_ClearNamePlates();
  d2_CopyCaption("");
  sv_SetStatusText("");
  d2_CutsceneActive = 1;
  sv_SetClockOff(1);
  cm_SkipEvents = 0;
  evt_UnloadAll();
  if (main_BookObject != 0)
    d3io_ReleaseObject(main_BookObject);
  if (snd_SfxEnabled != 0) {
    snd_ClearQueue();
    d3snd_DetachAll();
    if (snd_Bank != 0) {
      sb_UnloadSampleBank(snd_Bank);
      snd_Bank = 0;
      sb_UnloadSampleBank(snd_ThunderBank);
      snd_ThunderBank = 0;
      sb_UnloadSampleBank(snd_BookBank);
      snd_BookBank = 0;
      sb_UnloadSampleBank(snd_RoomBank);
      snd_RoomBank = 0;
      sb_UnloadSampleBank(snd_TransportBank);
      snd_TransportBank = 0;
      sb_UnloadSampleBank(ch_SndLib);
      ch_SndLib = 0;
    }
  }
  hst_ResetPlayerTexts();
  ai_ClearMissions();
  he_FreeEvents();
  he_CloseEventSlots();
  he_ReleaseEvents();
  sv_DestroyScreen();
  gm_ResetCharacters();
  gm_ClearBuildings();
  gm_ClearObjects();
  for (i = 0; i < 0x300; i++) {
    if (ch_List[i] != 0)
      ch_Delete(ch_List[i]);
  }
  if (d3t_SnowfallCurrent != 0) {
    d3t_FreeSnow(d3t_SnowfallCurrent);
    d3t_SnowfallCurrent = 0;
  }
  if (d3t_RainCur != 0) {
    d3t_DeleteRain(d3t_RainCur);
    d3t_RainCur = 0;
  }
  if (d3_Sky != 0) {
    for (i = 0; i < 6; i++) {
      if (d3_SkyLevelsTable[i] != 0) {
        d3sky_DeleteLayer(d3_Sky, d3_SkyLevelsTable[i]);
        d3_SkyLevelsTable[i] = 0;
      }
    }
    d3sky_Destroy(d3_Sky);
    d3_Sky = 0;
  }
  d3_FogByDistance = 0;
  if (d3t_SunRays != 0) {
    d3t_RemoveSunRays(d3t_SunRays);
    d3t_SunRays = 0;
  }
  d3t_CamMove = 0;
  init_FreeScenes();
  ai_FreePicture();
  anm_Free();
  ai_ResetMessages();
  udp_Exit();
  net_Close();
  /* the port's: the host's server ends with its game (the others' connections close), where the original's ran on
     until one of its connections failed */
  srv_Stop();
  main_UdpOpen = 0;
  d2_SetPointerSprite(0, 0);
  sv_PickedObject = 0;
  sv_PanelShown = 0;
  ai_PlayerBuilding = 0;
  ai_FallbackBuilding = 0;
}
/* 0x538140, "main_RundenBeginn": the start of a game round (main_Round): for every active character (kind 1 .. 8; in a network game only those 0x47e7f0 allows, not kind 7) the one-shot message texts are queued as AP events (he_AddApEvent decrements the counter byte of an existing entry): the outstanding bills of the title groups of the kinds 6 / 5, the items 0x2c1 / 0x15b / 0x2c4, the flags 0x100000 / 0x200000 of flags1cc (sent back cleared), the guild house (bld2) and the buildings of the character; finally the money delta (the free capacity of what it carries + 4 + the sum of the AP events of the character) */

void main_RundenBeginn(void) {
  GMCARRY carry;
  char b5[0x200], b6[0x200], b4[0x200];
  char b1[0x100], b2[0x100], b3[0x100], b0[0x100];
  char hdr[0x100] = "";
  AICHAR *ch;
  AIFIN *rec;
  AIBLD *r;
  char *e;
  int i, k, m, t;
  AISHARED region;

  net_PrintStats();
  net_ClearStats();
  sprintf(hdr, "main_RundenBeginn(): init round no %i", main_Round);
  /* the port's (docs/simulation.md, the AI): on every machine for every character, its draws from the round's
     stream and its sends applied in place. The original's network game began only the characters this machine runs
     (0x47e7f0, which also leaves out the history's characters) and sent the results; its offline game began every
     character, as single player and now every machine do */
  region = ai_SharedBegin(AI_PART_ROUND);
  for (i = 0; i < 768; i++) {
    ch = &ai_Chars[i];
    if (ch->id != 0xffff && ch->kind >= 1 && ch->kind <= 8) {
      if (AICHAR_IS_HUMAN(ch->kind) || ch->kind == AICHAR_COMPUTER) {
        rec = gm_PlayerRecord(ch);
        k = 0;
        do {
          t = gm_TitleJob(ch->id, k);
          if (gm_TitlesLeft(t) == 6) {
            txt_Format(b4, TXT_BERUF_BONUS_AP,
                       rec->jobByGroup[k] + TXT_BERUFE_MAENNLICH);
            e = (char *)he_AddApEvent(ch->id, b4, 1, 0);
            if (e != 0)
              *e = *e - 1;
          }
          k++;
        } while (k < 0x11);
      }
      m = ai_InventoryHas(ch, 0x2c1);
      if (m != 0) {
        txt_Format(b1, TXT_RB_AP_GEHSTOCK, 0xf2a);
        e = (char *)he_AddApEvent(ch->id, b1, 6, 0);
        if (e != 0)
          *e = *e - 1;
      }
      m = ai_InventoryHas(ch, 0x15b);
      if (m != 0) {
        txt_Format(b2, TXT_RB_AP_GEHSTOCK, 0xc5e);
        e = (char *)he_AddApEvent(ch->id, b2, 1, 0);
        if (e != 0)
          *e = *e - 1;
      }
      m = ai_InventoryHas(ch, ob_ANTIDOT) != 0;
      if ((ch->flags1cc & AI_CHF2_DRAIN_AP3) != 0) {
        if (m == 0) {
          txt_Format(b3, TXT_RB_AP_ANSCHLAG, TXT_OBJ_TRAUMGIFT_NAME);
          e = (char *)he_AddApEvent(ch->id, b3, -3, 0);
          if (e != 0)
            *e = *e - 1;
        }
        cm_SendSetField(ch->netId, 0x1cc, 4, 0, AI_CHF2_DRAIN_AP3);
      }
      if ((ch->flags1cc & AI_CHF2_DRAIN_AP8) != 0) {
        if (m == 0) {
          txt_Format(b0, TXT_RB_AP_ANSCHLAG, TXT_OBJ_LAEHMUNGSGIFT_NAME);
          e = (char *)he_AddApEvent(ch->id, b0, -8, 0);
          if (e != 0)
            *e = *e - 1;
        }
        cm_SendSetField(ch->netId, 0x1cc, 4, 0, AI_CHF2_DRAIN_AP8);
      }
      gm_CollectCarried(ch->id, &carry);
      if (ch->bld2 != 0 && (k = gm_BuildingSkill(ch->bld2, 3, 1)) != 0) {
        txt_Format(b5, TXT_RB_AP_WOHNSITZ, ch->bld2);
        e = (char *)he_AddApEvent(ch->id, b5, k, 0);
        if (e != 0)
          *e = *e - 1;
      }
      r = gm_BuildQuery(2, 4, ch->id, 5, 5);
      while (r != 0) {
        k = gm_BuildingSkill(r, 3, 1);
        if (k != 0) {
          txt_Format(b6, TXT_ABBRECHNUNG_AP_GEBAEUDE, r);
          e = (char *)he_AddApEvent(ch->id, b6, k, 0);
          if (e != 0)
            *e = *e - 1;
        }
        r = gm_BuildNext();
      }
      t = carry.capacity + 4;
      t += he_SumApEvents(ch->id);
      cm_SendMoneyDelta(ch->netId, t);
    }
  }
  ai_SharedEnd(region);
  /* the port's: the original's round start ran the ransom (main_BeginPlayerRound) after this sum, so that its AP event
     counts at the next round's */
  he_RunRoundEvents();
}

/* the port's: main_RundenBeginn ran at the day end's message (main_DayEndArrived), not yet in the round loop */
static int main_RoundBegun;

/* the port's (docs/simulation.md, the AI): the round begins at the day end's message (CMSYS_DAY_END, cm.c), the
   same point of the message stream on every machine. The round loop began it when its frames left the day, which
   the turns do not keep alike, while the round reads and clamps what the messages between could change (the AP,
   `money`, kept in 0 .. AI_ACTION_POINTS_MAX). Not for a loaded game's first day, whose round the loop leaves out */
void main_DayEndArrived(void) {
  if ((ai_GameFlags & (GAME_LOADED | GAME_NETSAVED)) != 0 || ai_GameOver != 0 || main_RoundBegun)
    return;
  main_RundenBeginn();
  main_RoundBegun = 1;
}

/* the port's (docs/simulation.md, the day's turn): the day master's steps 4 to 6 but the office check, in place on
   every machine in the round's region at the first of the day's barriers (main_AwaitDayTurn), after the master's
   steps 1 to 3 have arrived. The town offices are recalculated between the incomes and the upkeep outside the region:
   the town building they may build goes from the day's master alone (amt.c amt_FillTownOffice) */
static void main_DayIncomesTurn(void) {
  AISHARED region;
  int i;

  region = ai_SharedBegin(AI_PART_ROUND);
  gm_UpdateWorthMood();
  gm_EndDayIncomes(3);
  ai_SharedEnd(region);
  /* main_SettleRound clears these on the day's master alone, in place */
  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    ai_lpBuildings[i].roundInterest = 0;
    ai_lpBuildings[i].round51 = 0;
  }
  amt_RecalcTownOffices();
  region = ai_SharedBegin(AI_PART_ROUND);
  gm_CharacterUpkeep();
  gm_PayAllCharacterWages();
  ai_SharedEnd(region);
}

/* the port's (docs/simulation.md, the day's turn): the town's daily affairs of the daily event checks and the day
   master's steps 9 to 11, in place on every machine in the round's region at the second of the day's barriers, after
   the master's other steps have arrived. So the town's daily affairs, the statistics and the relations come after
   the founders and the councils */
static void main_DayTurn(void) {
  AISHARED region;
  int i;

  region = ai_SharedBegin(AI_PART_ROUND);
  he_PostDailyEvents();
  ai_RollCharFlags();
  ord_UpdateStatistics();
  for (i = 0; i < AI_MAX_CHARS; i++)
    cm_SendRelations(-1, ai_Chars[i].netId, 0, 3);
  cm_SendRelations(-1, -1, 0, 4);
  ai_SharedEnd(region);
}

/* the port's: this machine's player's round figures, taken at the day end for its round report */
static AIFIN main_ReportFigures;

/* the port's (docs/simulation.md, the round's figures): the original's round report (0x539870) rolled its own player's
   round figures into missionMoney and cleared them, on that machine alone, while the masters, the round's
   renovations and the windows' player command round_spending book every player's on every machine. At the day end's
   message every machine does it for every human's record and keeps its own player's figures for its report; a
   booking after the message goes into the next round's. The computers' records, which the original never cleared,
   are left as they were */
void main_CloseRoundFigures(void) {
  unsigned int done = 0;
  AIFIN *fin;
  int slot, i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    if (!AICHAR_IS_HUMAN(ai_Chars[i].kind))
      continue;
    fin = gm_PlayerRecord(&ai_Chars[i]);
    if (fin == 0)
      continue;
    slot = (int)(fin - gm_PlayerRecsArr);
    if (done & (1u << slot))
      continue;
    done |= 1u << slot;
    fin->missionMoney[AI_MISSION_MONEY_TRADE] += ai_Chars[i].v1a0 + ai_Chars[i].v1a4;
    if (i == ai_PlayerId)
      main_ReportFigures = *fin;
    fin->missionMoney[AI_MISSION_MONEY_THEFT] += fin->gangTakings + fin->burglaryTakings;
    fin->missionMoney[AI_MISSION_MONEY_LOOT] += fin->lootTakings;
    fin->missionMoney[AI_MISSION_MONEY_RANSOM] += fin->ransomTakings;
    fin->missionMoney[AI_MISSION_MONEY_MADE] += fin->madeValue;
    fin->burglaryTakings = 0;
    fin->gangTakings = 0;
    fin->lootTakings = 0;
    fin->ransomTakings = 0;
    fin->madeValue = 0;
    fin->spyPaid = 0;
    fin->upgradeSpent = 0;
    fin->renovationSpent = 0;
    fin->loansRepaid = 0;
    fin->customerPaid = 0;
    fin->cartSpent = 0;
    fin->buildPaid = 0;
  }
}

/* message record (0xf8 bytes) of 0x4c4b70 / 0x4e4060: kind byte +4, owner id +8, target +0xc, time stamp (the 0x770ae0 clock, 14 bytes) +0x28 .. +0x36, flag +0x36 = 1 */
/* clang-format off */
int gm_CharacterIncomes(unsigned short id, GMINCOME *out, unsigned char flags);  /* 0x4fa4b0, @original why: f3gm.c
   defines `unsigned id` (it masks the id itself); main_RoundReport pushes ai_PlayerId as an unmasked dword (byte-matched), the
   code of a call through an unsigned short parameter (an unsigned / int one gives movzx); no header declares it */
/* clang-format on */
/* the announcement message of the kind `kind` to the player's own character (fromId -1), stamped with the game clock */
#define MAIN_NOTE(m, kind)                                                     \
  do {                                                                         \
    memset(&(m), 0, sizeof(m));                                                \
    (m).type = (kind);                                                         \
    (m).fromId = -1;                                                           \
    (m).flags = 1;                                                             \
    (m).to = ai_Chars[ai_PlayerId].netId;                                      \
    (m).time = ai_Time_rec;                                                        \
  } while (0)

/* 0x5384e0, the round / day change of the player: fades out (BLACK), advances the clock copy (+1 when networked (ai_GameFlags bit 2) after the first round), queues the announcement messages of the kinds 0x66 / 0x70 / 0x68 / 0x85 / 0x7c / 0x93 / 0x84 /
   0x4c when none is pending (he_FindEvent), shows the balance page of the player (texts 0x1ef9 .. 0x1eff, 0x2051: the AP events of the player with their incomes / costs and the goods of gm_CollectCarried), takes the AP event costs, renovates the run-down
   buildings of the masters this machine runs (kind 0x1c message "renovieren") and spreads each character's goods value over its buildings as their work load (AIBLD.budget), then beams the figures of the characters home ("Beamed home") */
void main_EndRound(void) {
  GMCARRY
  carry; /* what gm_CollectCarried collects (the original's buffer sits at +0x1a8 of a 0x3b8 frame) */
  AICHAR *ch;
  short rid;
  AITIME clk, wx;
  D2FADE *fade;
  AIFIN *fin;
  AIBLD *b = 0;
  AIOBJ *obj;
  CHARACTER *fig;
  CHACTION *act;
  int season;
  int win, r, k, home;
  AISHARED region;
  CHARACTER *scene;
  int weight;

  fin = gm_PlayerRecord(&ai_Chars[ai_PlayerId]);
  fade = 0;
  gm_ClockSeason(&ai_Time_rec);
  clk = ai_Time_rec;
  if ((ai_GameFlags & GAME_NETWORK) != 0 && 1 < main_Round)
    clk.year++;
  season = sv_ClockSeason(&clk);
  ahm_FillSteps();
  fin->duelBias = 0.5f;
  fin->tavernChance = 1.0f;
  fin->pokerChance = 1.0f;
  if (main_GfxOn != 0) {
    d2_rRectDirty.right = 0;
    d2_rRectDirty.left = d2_ScreenWidth;
    d2_rRectDirty.top = 0;
    d2_rRectDirty.bottom = d2_ScreenHVar;
    if (main_NoRoundFade == 0) {
      fade = d2_StartFade(0, 0, d2_rRectDirty.left, d2_rRectDirty.bottom, "BLACK",
                          0, 1);
      while ((fade->flags & 4) == 0)
        sv_RunFrame(0, 0x24087);
      d2_ShowPicture(0x79d);
      d2_ReleaseFade(fade);
      d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x32, 10);
    }
  }
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    sv_NetworkSyncWait(0x24087);
  gm_CollectCarried(ai_PlayerId, &carry);
  sv_FillDayPhases(&clk);
  sv_SeasonState = sv_ClockSeason(&clk);
  gm_FindRichest(&rid, &k);
  k = 0;
  /* the port's: the day's weather is rolled once, in place on every machine, rand() seeded from simrng's state
     (read, not drawn). The original's round sent the system message 0 (the year and its machine's clock as the
     seed) from every machine, and each arrival rolled the day anew: the last one in the order stood */
  memset(&wx, 0, sizeof(wx));
  wx.year = clk.year;
  util_Seed(simrng_State());
  sv_SetupWeather(&wx, 1);
  sv_SetClockOff(1);
  /* the port's: the simulations are the town's, one record each made in place on every machine at the weather's
     point; the original posted them to the own player (MAIN_NOTE), one per machine over that machine's characters */
  if ((ai_GameFlags & GAME_TUTORIAL) == 0)
    he_MakeTownSims();
  /* the port's: the town's routines of the new day, made in place at its first minute (he.h he_TownDayBegins); the
     original's day master posted the routine, the market supervisor and the guard patrol and every machine its own
     night watchman after END_ROUND (main_GameLoop), outside the message order */
  he_TownDayBegins();
  if (cm_TutorialActive != 0 && he_FindEvent(1, 0, 0x85) == 0) {
    AIMSG msg;

    MAIN_NOTE(msg, 0x85);
    cm_SendLongMessage(&msg);
  }
  /* the port's: each human's title period's check, mission check and random messages, made in place on every
     machine; the original posted them to its own player (MAIN_NOTE), the random messages after the round's page and
     the mission check after END_ROUND, outside the message order */
  he_MakeHumanEvents();
  /* the port's: the graveyards' workers are the town's, one record made in place on every machine; the original posted
     it to the own player (MAIN_NOTE), one per machine over every graveyard */
  he_MakeGraveyardWorkers();
  if (he_FindEvent(1, 0, 0x84) == 0 && ai_GamePanel.byte[3] != 0) {
    AIMSG msg;

    MAIN_NOTE(msg, 0x84);
    cm_SendLongMessage(&msg);
  }
  if (sv_PanelForm != -1)
    d2_SetViewEnabled(sv_PanelForm, 0);
  he_ShowEventBar(0xffff);
  if (main_GfxOn != 0) {
    win = sv_CreateScrollForm();
    d2_SetForm(win, 2);
    io_PrintText(TXT_BUTTON_WEITER);
    d2_CreateScrollButtons(-1, -1, d2_LastWindow, d2_GetViewWin(win, 1), 0x767);
    d2_WinsTbl[d2_GetViewWin(win, 1)].visible = 0x18;
    d2_SetForm(win, 1);
    io_PrintText(TXT_RB_ARBEITSZEIT, &clk, (int)gm_DayStartHours[season],
                 (int)gm_DayEndHours[season] % 0xc);
    io_PrintText(TXT_PANEL_AP);
    io_PrintText(TXT_PANEL_AP_RUNDEN, ai_Chars[ai_PlayerId].v190);
    k = 0;
    do {
      if ((he_ApEvents[k].income != 0 || he_ApEvents[k].cost != 0 ||
           he_ApEvents[k].name[0] != 0) &&
          he_ApEvents[k].key == ai_PlayerId) {
        if (he_ApEvents[k].income != 0) {
          if (he_ApEvents[k].income >= 0)
            io_PrintText(TXT_PANEL_AP + 3, he_ApEvents[k].name,
                         he_ApEvents[k].income);
          else
            io_PrintText(TXT_PANEL_AP + 2, he_ApEvents[k].name,
                         he_ApEvents[k].income);
        } else if (he_ApEvents[k].cost > 0)
          io_PrintText(TXT_PANEL_AP + 5, he_ApEvents[k].name,
                       he_ApEvents[k].cost);
        else if (he_ApEvents[k].cost < 0)
          io_PrintText(TXT_PANEL_AP + 4, he_ApEvents[k].name,
                       he_ApEvents[k].cost);
        else
          io_PrintText(TXT_PANEL_AP + 2, he_ApEvents[k].name);
      }
      k++;
    } while (k < 0x100);
    k = 0;
    while (carry.goods[k].good != 0 && k < 9) {
      io_PrintText(TXT_PANEL_AP + 4, carry.goods[k].good + TXT_AEMTER_MAENNLICH,
                   carry.goods[k].amount);
      k++;
    }
    io_PrintText(TXT_PANEL_AP + 1, ai_Chars[ai_PlayerId].money);
    r = sv_RunFrame(main_EndRound, 0x24087);
    while (r != 0) {
      if (d2_ClickId == D2CLICK_TEXT || dii_Last == DIK_RETURN || main_AutoPlay != 0) /* the port's AUTOPLAY */
        sv_PopRequest = 1;
      r = sv_RunFrame(main_EndRound, 0x24087);
    }
    fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x1e, 1);
    while ((fade->flags & 4) == 0)
      sv_RunFrame(0, sv_FrameMask | 0x80);
    sv_DestroyScrollForm();
#ifdef REGUILD_TARGET_tl
    d2_HidePicture(); /* tl: the background picture (d2.c) */
#else
    main_Nothing();
#endif
  }
  cm_SendMoveGoodsUnchecked(-1, ai_Chars[ai_PlayerId].netId, ai_OwnPlayer,
                            -he_SumApEventCosts(ai_PlayerId));
  cm_SendExSysMessage(CMSYS_END_ROUND, 0);
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    sv_NetworkSyncWait(0x24087);
  d2_rRectDirty.right = sv_ViewRectRight;
  d2_rRectDirty.left = sv_ViewRectLeft;
  d2_rRectDirty.top = sv_ViewRectTop;
  d2_rRectDirty.bottom = sv_ViewRectBottom;
  init_AfterTownLoad();
  sv_SetPanelEnabled(1);
  sv_RedrawScreen();
  if (main_GfxOn != 0) {
    if (fade != 0)
      d2_ReleaseFade(fade);
    d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x32, 10);
  }
  if (sv_PanelForm != -1)
    d2_SetViewEnabled(sv_PanelForm, 1);
  if ((ai_GameFlags & GAME_SINGLE) != 0) {
    b = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
    obj = gm_Query(b->objList, 1, 4, 0x1d);
    while (obj != 0) {
      scene = obj->sceneObj;
      b = gm_BuildQuery(1, 1, obj->cart.bldId);
      if (b != 0 && (ch = &ai_Chars[b->owner]) != 0 && ai_IsHome(ch) && !AI_IS_HISTORY_CHAR(ch))
        ch_SetVisible(scene, 1);
      else
        ch_SetVisible(scene, 0);
      obj = gm_QueryNext();
    }
  }
  /* the port's (docs/simulation.md, the AI): the renovations and the buildings' budgets on every machine for
     every character, at the sync wait's message point, the draws from the round's stream; a renovation's payment
     and event go as one group from the character's home machine (aishared.h), as its event needs one sender */
  region = ai_SharedBegin(AI_PART_ROUND);
  k = 0;
  do {
    if (ai_Chars[k].id != 0xffff && ai_Chars[k].kind != AICHAR_PLAYER &&
        ai_Chars[k].kind != AICHAR_NETPLAYER) {
      int value;
      float cost, budget;

      value = gm_GetGoodsValue(&ai_Chars[k]) * 0x4b;
      weight = 0;
      b = gm_BuildQuery(1, 4, k);
      while (b != 0) {
        if (gm_BuildingClass(b->type) == 1 || gm_BuildingClass(b->type) == 4 ||
            gm_BuildingClass(b->type) == 2 || ai_BTypesPtr[b->type].kind == 0x13 ||
            ai_BTypesPtr[b->type].kind == 4 || ai_BTypesPtr[b->type].kind == 0x10 ||
            ai_BTypesPtr[b->type].kind == 5 || ai_BTypesPtr[b->type].kind == 9) {
          if (ai_BTypesPtr[b->type].level == 1)
            weight += 2;
          else if (ai_BTypesPtr[b->type].level == 2)
            weight += 4;
          else if (ai_BTypesPtr[b->type].level == 3)
            weight += 8;
        }
        /* who renovates: the original's master gate (0x47dd90: kinds 2 .. 5) and a foreman (the port's: every machine
           renovated one with its own rand() and charged it once per machine), now without the machine's share */
        if (ai_WorksForMaster(&ai_Chars[k]) != 0 || ai_Chars[k].kind == AICHAR_FOREMAN) {
          if (gm_BuildingLevel(b) < util_Random(0x5a)) {
            cost = (float)gm_EquipmentValue(b, 100) * 0.005f;
            if (32.0f > cost)
              cost = 32.0f;
            budget = (float)value;
            if (budget * 0.75f > cost) {
              AIMSG msg;

              memset(&msg, 0, sizeof(msg));
              msg.type = 0x1c;
              msg.fromId = -1;
              msg.flags = 1;
              msg.arg[1] = 10;
              msg.to = ai_Chars[k].netId;
              msg.arg[0] = b->id;
              home = cm_HomeBegin(&ai_Chars[k]);
              cm_BeginGroup("renovieren");
              cm_SendMoveGoods(-1, ai_Chars[k].netId, ai_OwnPlayer, (int)cost);
              cm_SendLongMessage(&msg);
              cm_EndGroup("renovieren");
              cm_HomeEnd(home);
              fin = gm_PlayerRecord(&ai_Chars[k]);
              if (fin != 0)
                fin->renovationSpent = (int)(fin->renovationSpent + cost);
              value = (int)(budget - cost);
            }
          }
        }
        b = gm_BuildNext();
      }
      b = gm_BuildQuery(1, 4, k);
      while (b != 0) {
        if (gm_BuildingClass(b->type) == 1 || gm_BuildingClass(b->type) == 4 ||
            gm_BuildingClass(b->type) == 2 || ai_BTypesPtr[b->type].kind == 0x13 ||
            ai_BTypesPtr[b->type].kind == 4 || ai_BTypesPtr[b->type].kind == 0x10 ||
            ai_BTypesPtr[b->type].kind == 5 || ai_BTypesPtr[b->type].kind == 9) {
          if (ai_BTypesPtr[b->type].level == 1) {
            b->budget = value * 2 / weight;
            b->budget = b->budget < 0 ? 0 : b->budget;
            if (ai_BTypesPtr[b->type].kind == 5)
              b->budget = b->budget < 192000 ? b->budget : 192000;
            else
              b->budget = b->budget < 64000 ? b->budget : 64000;
          } else if (ai_BTypesPtr[b->type].level == 2) {
            b->budget = value * 4 / weight;
            b->budget = b->budget < 0 ? 0 : b->budget;
            if (ai_BTypesPtr[b->type].kind == 5)
              b->budget = b->budget < 320000 ? b->budget : 320000;
            else
              b->budget = b->budget < 128000 ? b->budget : 128000;
          } else if (ai_BTypesPtr[b->type].level == 3) {
            b->budget = value * 8 / weight;
            b->budget = b->budget < 0 ? 0 : b->budget;
            if (ai_BTypesPtr[b->type].kind == 5)
              b->budget = b->budget < 640000 ? b->budget : 640000;
            else
              b->budget = b->budget < 256000 ? b->budget : 256000;
          }
        }
        b = gm_BuildNext();
      }
    }
    k++;
  } while (k < 0x300);
  ai_SharedEnd(region);
  for (k = 0; k < 0x300; k++) {
    if (ai_Chars[k].id != 0xffff) {
      ai_Chars[k].flags1c8 &= ~(AI_CHF_SENT_HOME | AI_CHF_SENT_TO_WORK);
      /* the port's: every master of an owned business (ai.c ai_MasterShared), as it runs on every machine */
      if (ai_MasterShared(&ai_Chars[k]))
        ai_Chars[k].budget = ai_Chars[k].bld->budget;
    }
  }
  for (k = 0; k < 0x300; k++) {
    int x, y, place;

    x = -1;
    y = -1;
    if (ai_Chars[k].scene != 0 &&
        he_FindFigurePlace(&ai_Chars[k], &x, &y, &place) != 0) {
      fig = ai_Chars[k].scene;
      if (x != fig->group || y != fig->scriptGroup) {
        if (fig->scriptId != -1)
          evt_Stop(evt_FindById(fig->scriptId));
        ch_StopActions(ai_Chars[k].scene);
        if (y != -1 &&
            (act = ch_AddAction(ai_Chars[k].scene, 0x33, place, x, y)) != 0)
          strcpy(act->why, "Beamed home");
      }
    }
    if ((ai_GameFlags & GAME_SINGLE) != 0 && ai_Chars[k].scene != 0 &&
        ai_Chars[k].kind == AICHAR_SPAWNED && ai_Chars[k].job == 0)
      cm_SendKillCharacter(ai_Chars[k].netId, 1);
  }
  hst_SeedPending = 1;
  amt_TellOpenOffices(&ai_Chars[ai_PlayerId]);
  snd_FadeMusic(1.0f, 2000);
}
/* 0x539620, replaces a dead / imprisoned player (character slot p, kind 6 and health 0) by a new figure: with no
   slot of kind 6 and health left it sets ai_GameOver; the character's events (he_Evts as AIJOB records) whose
   kind is in la are closed (he_FreeEvent), and a second walk (terminated by lb, comparing la) sets their stage
   to -1; the kind becomes 5, the name is taken from TXT_MAENNERNAMEN_DEUTSCH (flag9 clear, random 0xbf) or
   TXT_FRAUENNAMEN_DEUTSCH (random 0x70), seq takes the old ai_NextCharNumber (then raised) and the eight ids are
   reset; finally every party record (cm_Parties_arr, G28REC) the character is a member of, with a kind 3 .. 9, is
   cleared (cm_ClearParty; the port's: cancelled, cm_SendCancelParty). */

void main_ReplaceFigure(unsigned p) {
  int la[15] = {0x5d, 0x11, 0x30, 0x35, 0x42, 0x60, 0x4b, 0x5b,
                0x5c, 0x5a, 0x46, 0x2e, 0x2d, 0x41, 0};
  int lb[3] = {0x45, 0x47, 0};
  AICHAR *ch;
  AIJOB *e;
  G28REC *pt;
  int i, j, n;

  n = 0xffff;
  for (i = 0; i < 768; i++) {
    if (ai_Chars[i].kind == AICHAR_PLAYER && ai_Chars[i].health != 0) {
      n = i;
      break;
    }
  }
  if (n == 0xffff) {
    ai_GameOver = 1;
    return;
  }
  if (ai_Chars[p].kind == AICHAR_PLAYER && ai_Chars[p].health == 0) {
    ch = &ai_Chars[p];
    e = he_Evts;
    do {
      if (e->kind != 0 && e->chr == p) {
        for (j = 0; la[j] != 0; j++) {
          if (la[j] == (unsigned char)e->kind) {
            he_FreeEvent(e);
            break;
          }
        }
        for (j = 0; lb[j] != 0; j++) {
          if (la[j] == (unsigned char)e->kind) {
            e->stage = -1;
            break;
          }
        }
      }
      e++;
    } while ((int)e < (int)(he_Evts + 0x400));
    ch->kind = AICHAR_COMPUTER;
    if (ch->sex == 0) {
      strcpy(ch->first, txt_Ptrs[TXT_MAENNERNAMEN_DEUTSCH + util_Random(0xbf)]);
    } else {
      strcpy(ch->first, txt_Ptrs[TXT_FRAUENNAMEN_DEUTSCH + util_Random(0x70)]);
    }
    ch->w050 = (unsigned short)ai_NextCharNumber;
    memset(ch->relatives, 0xff, sizeof(ch->relatives));
    ai_NextCharNumber = ai_NextCharNumber + 1;
    /* the original walks the records by their kind byte, 8 bytes into each */
    for (pt = cm_Parties_arr; (intptr_t)&pt->kind < (intptr_t)&cm_Parties_arr[96].kind;
         pt++) {
      if (pt->used != 0) {
        if (cm_IsPartyMember(ch->netId, pt) != 0 &&
            (pt->kind == 3 || pt->kind == 5 || pt->kind == 4 || pt->kind == 6 ||
             pt->kind == 9 || pt->kind == 7))
          cm_SendCancelParty(pt->id); /* the port's: the end as a message (cmscene.c, the shared lifetime) */
      }
    }
  }
}
/* 0x539870, the end of the round report of the player: the bookkeeping page (BLACK fade, the scroll form
   sv_CreateScrollForm, the loop 0x5309a0 until a click or Enter): the character's wage and goods bought, the
   round record's (AIFIN, gm_PlayerRecord) costs and incomes (texts 0x2005 .. 0x204e), the balance of every
   building the player owns or masters (gm_BuildingBalance), the interest of the loans its banks gave and of its
   own loans (the loan events, interest * 0.01 * amount, truncated per step), the office wages and the other
   incomes (GMINCOME); then the round parts are rolled into AIFIN.missionMoney and cleared (the port's: at the
   day end, main_CloseRoundFigures). When the balance goes
   negative (gm_IsBankrupt) a bankruptcy scene party (kind 9) runs and, with main_ReplaceFigureOn set, the
   figure is replaced (main_ReplaceFigure) */

void main_RoundReport(void) {
  G28REC msg; /* the bankruptcy scene party */
  int bal
      [0x15]; /* gm_BuildingBalance's summary: [3] / [0x10] costs, [0x11] income, [0x14] net */
  GMINCOME inc;
  GMDATE date;
  AIJOB *loans[9];
  ORDWAGES wages;
  D2FADE *fade;
  AIFIN *fin, *fig;
  AIBLD *b;
  AIJOB *o;
  int iv, cash, v, t, win, nrow, i, j, k;
  int costs, net, income, wageCost, incomeSum;

  iv = 0;
  costs = 0;
  wageCost = 0;
  incomeSum = 0;
  fade = 0;
  sv_QuickJump.panelFlag = 0;
  if (main_GfxOn != 0) {
    fade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x1e, 1);
    while ((fade->flags & 4) == 0)
      sv_RunFrame(0, sv_FrameMask);
  }
  fin = gm_PlayerRecord(&ai_Chars[ai_PlayerId]);
  d3_SetObjectPos(d3_pCamera, &fin->camPos.v);
  d3_SetObjectRot(d3_pCamera, &fin->camRot);
  if (main_GfxOn != 0) {
    net = 0;
    d2_SetPointerSprite(0, 0);
    sv_ClosePanelWidgets();
    sv_SetScreenCenter(0x24087);
    win = sv_CreateScrollForm();
    d2_CentreViewWindows(win);
    if (fade != 0) {
      d2_ReleaseFade(fade);
      fade = 0;
    }
    d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x1e, 10);
    d2_SetForm(win, 2);
    io_PrintText(TXT_BUTTON_WEITER);
    gm_ClockToDate(&ai_Time_rec, &date);
    d2_SetForm(win, 1);
    io_PrintText(TXT_AR_2_UEBERSCHRIFT);
    /* the character's own money: wage in, goods bought out */
    cash = ai_Chars[ai_PlayerId].wage - ai_Chars[ai_PlayerId].spent198;
    income = ai_Chars[ai_PlayerId].wage - ai_Chars[ai_PlayerId].spent198;
    if (ai_Chars[ai_PlayerId].wage != 0)
      io_PrintText(TXT_AR_2_PUNKTE_VERKAUF, ai_Chars[ai_PlayerId].wage);
    if (ai_Chars[ai_PlayerId].spent198 != 0)
      io_PrintText(TXT_AR_2_PUNKTE_EINKAUF, ai_Chars[ai_PlayerId].spent198);
    /* the round's record: the costs, then the incomes (the port's: as the day end took them) */
    fig = &main_ReportFigures;
    if (fig->upgradeSpent != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_GEB_ERWEITERUNG, fig->upgradeSpent);
      cash -= fig->upgradeSpent;
      costs = fig->upgradeSpent;
    }
    if (fig->renovationSpent != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_REPERATUR, fig->renovationSpent);
      cash -= fig->renovationSpent;
      costs += fig->renovationSpent;
    }
    if (fig->loansRepaid != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_TILGUNG, fig->loansRepaid);
      cash -= fig->loansRepaid;
      costs += fig->loansRepaid;
    }
    if (fig->customerPaid != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_HANDGELD, fig->customerPaid);
      cash -= fig->customerPaid;
      costs += fig->customerPaid;
    }
    if (fig->buildPaid != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_GEB_BAU, fig->buildPaid);
      cash -= fig->buildPaid;
      costs += fig->buildPaid;
    }
    if (fig->spyPaid != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_FINSTERE_MASSNAHMEN, fig->spyPaid);
      cash -= fig->spyPaid;
      costs += fig->spyPaid;
    }
    if (fig->burglaryTakings != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_EINBRUCH, fig->burglaryTakings);
      cash += fig->burglaryTakings;
      income += fig->burglaryTakings;
    }
    if (fig->gangTakings != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_TASCHENDIEBSTAHL, fig->gangTakings);
      cash += fig->gangTakings;
      income += fig->gangTakings;
    }
    if (fig->lootTakings != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_PLUENDERUNG, fig->lootTakings);
      cash += fig->lootTakings;
      income += fig->lootTakings;
    }
    if (fig->ransomTakings != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_LOESEGELD, fig->ransomTakings);
      cash += fig->ransomTakings;
      income += fig->ransomTakings;
    }
    if (fig->cartSpent != 0) {
      io_PrintText(TXT_AR_2_PUNKTE_SONSTIGE, fig->cartSpent);
      cash -= fig->cartSpent;
      costs += fig->cartSpent;
    }
    if (cash == 0)
      io_PrintText(TXT_AR_2_PUNKTE_KEINE_UMSAETZE);
    else
      io_PrintText(TXT_ARM_GESAMT_3, cash);
    d2_SetForm(win, 3);
    d2_LastWindowPtr->font = 0x55;
    io_PrintText(TXT_AR_UEBERSCHRIFT);
    d2_SetForm(win, 1);
    io_PrintText((intptr_t)"$N");
    /* the buildings the player owns or masters */
    b = gm_BuildQuery(1, 6);
    while (b != 0) {
      if (b->owner == ai_PlayerId || b->masterId == ai_PlayerId) {
        t = gm_BuildingClass(b->type);
        v = gm_BuildingBalance(b, ai_PlayerId, bal);
        if (v != 0 || (t != 5 && t != 6)) {
          wageCost += bal[3];
          costs += bal[0x10];
          income += bal[0x11];
          net += bal[0x14];
        }
      }
      b = gm_BuildNext();
    }
    /* the interest of the loans the player's banks gave */
    nrow = gm_BuildingEvents(ai_PlayerId, 0, 0xffff, loans);
    j = 0;
    v = 0;
    if (nrow > 0) {
      do {
        o = loans[j];
        income = (int)(income + (o->loanInterest * 0.01) * o->loanAmount);
        v = (int)(v + (o->loanInterest * 0.01) * o->loanAmount);
        net = (int)(net + (o->loanInterest * 0.01) * o->loanAmount);
        j++;
      } while (j < nrow);
      if (v != 0)
        io_PrintText(TXT_ARM_ZINS_EINNAHMEN, v);
    }
    /* the wages of the offices */
    if (ai_Chars[ai_PlayerId].officeKind != 0 ||
        ai_Chars[ai_PlayerId].secondOffice != 0) {
      gm_CharacterWages(ai_PlayerId, 0, &wages);
      t = ai_Chars[ai_PlayerId].sex != 0 ? TXT_AEMTER_WEIBLICH
                                         : TXT_AEMTER_MAENNLICH;
      if (ai_Chars[ai_PlayerId].officeKind != 0)
        io_PrintText(TXT_ARM_EINKOMMEN, ai_Chars[ai_PlayerId].officeKind + t,
                     wages.amount);
      if (ai_Chars[ai_PlayerId].secondOffice != 0)
        io_PrintText(TXT_ARM_EINKOMMEN, ai_Chars[ai_PlayerId].secondOffice + t,
                     wages.amount2);
      t = wages.amount + wages.amount2;
      net += t;
      income += t;
    }
    /* the character's other incomes */
    if (gm_CharacterIncomes(ai_PlayerId, &inc, 0) != 0) {
      i = 0;
      do {
        if (inc.kind[i] == 0)
          break;
        io_PrintText((intptr_t)"$L%s %i%%:$R-%T$A",
                     inc.kind[i] + TXT_STATISTIK_RUNDEN_ENDE_STEUERN,
                     inc.rate[i], inc.amount[i]);
        t = inc.amount[i];
        net -= t;
        costs += t;
        incomeSum += t;
        i++;
      } while (i < 6);
    }
    if (wageCost != 0)
      io_PrintText(TXT_ARM_PERSONAL_GESAMT, wageCost);
    /* the interest of the player's own loans */
    j = gm_CreditEvents(ai_PlayerId, 0, loans);
    iv = 0;
    k = 0;
    if (0 < j) {
      do {
        o = loans[k];
        costs = (int)(costs + (o->loanInterest * 0.01) * o->loanAmount);
        iv = (int)(iv + (o->loanInterest * 0.01) * o->loanAmount);
        net = (int)(net - (o->loanInterest * 0.01) * o->loanAmount);
        k++;
      } while (k < j);
    }
    if (costs != 0 && iv != 0)
      io_PrintText(TXT_ARM_ZINS_AUSGABEN, iv);
    io_PrintText(TXT_ARM_GESAMT_3, net);
    income -= costs;
    if (income > 0)
      io_PrintText(TXT_ARM_RUNDEN_GEWINN, income);
    else if (income < 0)
      io_PrintText(TXT_ARM_RUNDEN_VERLUST, income);
    t = gm_GetGoodsValue(&ai_Chars[ai_PlayerId]);
    io_PrintText(TXT_AR_4, ((t - incomeSum) - wageCost) - iv);
    he_ShowEventBar(0xffff);
    d2_ClearSurface(d2_ScreenSurf);
    d2_ShowPicture(0x79d);
    main_NoRoundFade = 1;
    d2_rRectDirty.right = 0;
    d2_rRectDirty.left = d2_ScreenWidth;
    d2_rRectDirty.top = 0;
    d2_rRectDirty.bottom = d2_ScreenHVar;
    d2_SetForm(win, 1);
    t = d2_LastWindow;
    d2_SetForm(win, 2);
    io_PrintText(TXT_BUTTON_WEITER);
    d2_CreateScrollButtons(-1, -1, d2_LastWindow, t, 0x767);
    d2_WinsTbl[t].visible = 0x18;
    sb_PlaySample(0, "RollenKurz_s_01", 1, 0x3f, 0x7f, 0, 0);
    t = sv_RunFrame(main_RoundReport, 0x24087);
    while (t != 0) {
      sv_ScrollFormAnimate();
      if (d2_ClickId == D2CLICK_TEXT || dii_Last == DIK_RETURN || main_AutoPlay != 0) /* the port's AUTOPLAY */
        sv_PopRequest = 1;
      t = sv_RunFrame(main_RoundReport, 0x24087);
    }
    sv_DestroyScrollForm();
  }
  /* the round's parts went into the totals and were cleared at the day end (the port's: main_CloseRoundFigures) */
  memset(&main_ReportFigures, 0, sizeof(main_ReportFigures));
  if (fade != 0) {
    d2_ReleaseFade(fade);
    fade = 0;
  }
  if (gm_IsBankrupt(&ai_Chars[ai_PlayerId], -(incomeSum + wageCost + iv)) !=
      0) {
    memset(&msg, 0, sizeof(msg));
    msg.kind = 9;
    msg.flags = 0x60;
    msg.thing = -1;
    msg.used = 1;
    msg.host = ai_Chars[ai_PlayerId].netId;
    msg.members[0] = msg.host;
    if (fade != 0)
      d2_ReleaseFade(fade);
    cm_ExecCutscene(&msg);
    if (main_ReplaceFigureOn != 0)
      main_ReplaceFigure(ai_PlayerId);
    main_ReplaceFigureOn = 0;
  }
}

float gm_TitlePeriodServed(int n, struct AITIME *out);

/* 0x53a250, the daily update of the figure i by its kind: kinds 6 / 7 get the field delta 0x174 (AICHAR.jobDays, the
   days in the job) = 1 sent; kinds 0 .. 9 otherwise the same delta when the character has a building or is of the
   kind 1 / 2 / 4 / 5, and for a character with a job the master exam: with no exam event (he 0x24) pending, titles
   left (gm_TitlesLeft 1 .. 5), the title period served counting this day (gm_TitlePeriodServed >= 1.0) and money
   not negative, the long message 0x24 is sent, the master exam log line formatted and 4 money taken
   (gm_SendMoneyDelta) */
void main_UpdateFigure(int i) {
  AICHAR *c;
  int left;
  AIJOB *ev;
  float f;
  AITIME when; /* gm_TitlePeriodServed's completion date (not used here) */
  AIMSG msg;
  char txt[256];

  if (ai_Chars[i].kind != AICHAR_PLAYER && ai_Chars[i].kind != AICHAR_NETPLAYER && ai_Chars[i].kind < AICHAR_FIRST_SPECIAL) {
    int one;

    c = &ai_Chars[i];
    one = 1;
    if (ai_Chars[i].bld != 0 || ai_Chars[i].kind == AICHAR_COMPUTER ||
        ai_Chars[i].kind == AICHAR_FOREMAN || ai_Chars[i].kind == AICHAR_MASTER ||
        ai_Chars[i].kind == AICHAR_FOUNDER) {
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldValues(4, 1, 0x174, &one);
      cm_SendFieldDeltas();
    }
    if (ai_Chars[i].jobId != 0) {
      /* the master exam: due once the title period is served (counted with this day) */
      left = gm_TitlesLeft(ai_Chars[i].jobId);
      ev = he_FindEvent(2, 2, c->id, 0, 0x24);
      c->jobDays++;
      f = gm_TitlePeriodServed(i, &when);
      c->jobDays--;
      if (ev == 0 && left != 0 && left < 6 && f >= 1.0 &&
          ai_Chars[i].money >= 0) {
        memset(&msg, 0, sizeof(msg));
        msg.arg[3] = 0;
        msg.arg[1] = 0;
        msg.type = 0x24;
        msg.to = c->netId;
        msg.fromId = -1;
        msg.flags = 0x11;
        msg.arg[2] = 1;
        msg.arg[0] = msg.to;
        cm_SendLongMessage(&msg);
        sprintf(txt,
                "MeisterPr\xfc"
                "fung started: player_id:%i beruf:%i grad:%i",
                c->netId, c->jobId, left + 1);
        gm_SendMoneyDelta(c->netId, -4);
      }
    }
  } else if (AICHAR_IS_HUMAN(ai_Chars[i].kind)) {
    int one = 1;

    c = &ai_Chars[i];
    cm_BeginFieldBlock(c, c->netId);
    cm_AddFieldValues(4, 1, 0x174, &one);
    cm_SendFieldDeltas();
  }
}
/* 0x53a450, per-frame update of every character (768, ai_Chars): a figure with a job or a title goes through main_UpdateFigure; a bankrupt kind 2 / 4 / 5 loses health (the float at +0x1c plus 5); a set +0x1b1 byte is sent as a field delta (0xff) */

void main_UpdateFigures(void) {
  AICHAR *ch;
  unsigned char on;
  int i, k;

  for (i = 0; i < 768; i++) {
    ch = &ai_Chars[i];
    if (ch->id != 0xffff) {
      if (ch->jobId != 0 || ch->title != 0)
        main_UpdateFigure(i);
      if (ch->kind == AICHAR_MASTER || ch->kind == AICHAR_COMPUTER || ch->kind == AICHAR_FOUNDER) {
        if (gm_IsBankrupt(ch, 0) != 0) {
          k = (int)-(ch->f01c + 5.0f);
          gm_AddHealth(ch->id, k);
        }
      }
      if (ch->heldRounds > 0) {
        on = 0xff;
        cm_BeginFieldBlock(ch, ch->netId);
        cm_AddFieldValues(1, 1, (int)((char *)&ch->heldRounds - cm_FieldObject),
                          &on);
        cm_SendFieldDeltas();
      }
    }
  }
}

#define MAIN_ME                                                                \
  ai_PlayerChar /* the player's character (ai_PlayerChar: unsigned short *) */

/* 0x53a520, settles the round for the player pl: every building of pl loses its round sums and the 0x3800 flags; the kinds 4 / 0x10 / 0x13 (stores) age their objects (+0x37 by the
   rank of the target building, message 0x2b / 0xe), the kind 5 clears its three records and pays the owner level * 16000 below a worth of 160000, the kinds 0xb .. 0xd (the player's) check the
   master (cm_SendHire / flags1b4 bit 0), the kind 0x1d runs the graveyard; a building whose master is the player gets the 0x1b equipment message; buildings of a player that is gone or
   kind 0 / 0xd go to the player (cm_SendOwnership, 0x1b, a 0x31 for every character living there); most kinds wear down (gm_ChangeBuildingState -2 .. -4 with 69 percent). Then every building of pl
   pays its workers (gm_ListWorkers's lists: wage * wageRate / 100, AICHAR.wage), places the ones without a figure on the stage, moves their opinion of pl by wageRate / workRate, lets the
   unhappy ones quit (message 0x33 / 0x34 in 4 .. 9 hours) and lose 10 percent of the skills +0x82 / +0x83 above 42, pays the others of the list, and moves the goods of gm_BuildingBalance's summary.
   sv_PumpNet and Sleep(20) every 0x20 messages */
void main_SettleRound(unsigned short pl) {
  int sum[0x15]; /* gm_BuildingBalance's summary (0x15 ints) */
  int cnt;
  int n;
  AIBLD *c;
  AIBLD *p;
  AIOBJ *o;
  AICHAR *ps;

  cnt = 0;
  c = ai_lpBuildings;
  {
    for (n = 0; n < 0x100; n++, c++) {
      if (c->type != 0 && c->owner == pl) {
        AIBTYPE *bt = &ai_BTypesPtr[c->type];
        char kind;

        c->round51 = 0;
        c->roundInterest = 0;
        c->roundIncome = 0;
        if ((c->flags5a & 0x800) || (c->flags5a & 0x1000) ||
            (c->flags5a & 0x2000)) {
          cm_SendSetField(c->id, 0x5a, 2, 0, 0x3800);
          cnt++;
        }
        kind = bt->kind;
        if (kind == 4 || kind == 0x10 || kind == 0x13) {
          o = gm_Query(c->objList, 1, 0, 0xca);
          while (o != 0) {
            cnt++;
            if (o->report.know <= 5)
              cm_SendMoveObject(c->id, -1, o->objId);
            else {
              AIBLD *t = gm_FindBuildingById(o->report.bld);

              if (t != 0) {
                signed char age =
                    o->report.know - (signed char)gm_BuildingRank(t) * 2;

                age = age < 0 ? 0 : age;
                cm_BeginFieldBlock(o, o->objId);
                cm_AddFieldDelta(1, 1, (char *)&o->report.know - cm_FieldObject,
                                 &age);
                cm_SendFieldDeltas();
              } else
                cm_SendDeleteObject(o->objId);
            }
            o = gm_QueryNext();
          }
        } else if (kind == 5) {
          int zero = 0;
          int i;

          cm_BeginFieldBlock(c, c->id);
          for (i = 0; i < 3; i++)
            cm_AddFieldValue(4, 1, (char *)&c->plants + i * 12 - cm_FieldObject,
                             &zero);
          cm_SendFieldValues();
          cnt++;
          if (ai_Chars[pl].kind != AICHAR_PLAYER && ai_Chars[pl].kind != AICHAR_NETPLAYER &&
              gm_GetGoodsValue(&ai_Chars[pl]) < 160000) {
            cnt++;
            cm_SendMoveGoods(ai_Chars[pl].netId, -1, ai_OwnPlayer,
                             (unsigned char)bt->level * 16000);
          }
        } else if (kind == 0xd || kind == 0xc || kind == 0xb) {
          if (c->owner == MAIN_ME->id) {
            AICHAR *m = gm_FindCharacterByMaster(c);

            if (m == 0) {
              cnt++;
              cm_SendHire(c, AICHAR_FOREMAN, 0, ai_BTypesPtr[c->type].jobs[0]);
            } else if ((m->flags1b4 & AI_WORK_ORDER_ACTIVE) == 0) {
              AIWORKSET ws;

              ws = m->workSet;
              ws.flags |= AI_WORK_ORDER_ACTIVE;
              cm_BeginFieldBlock(m, m->netId);
              cm_AddFieldDelta(4, 1, (char *)&m->flags1b4 - cm_FieldObject,
                               &ws);
              cm_SendFieldDeltas();
            }
          }
        } else if (kind == 0x1d)
          gv_GraveyardTurn(c);
        if (c->masterId == MAIN_ME->id && (c->flags5a & 3) == 0) {
          kind = bt->kind;
          if (kind != 1 && kind != 3 && kind != 6 && kind != 10 && kind != 11 &&
              kind != 12 && kind != 13 && kind != 15 && kind != 0x1c &&
              kind != 0x1b && kind != 0x1a && kind != 0x19 && kind != 0x18 &&
              kind != 0x17) {
            AIMSG msg1; /* 0x1b to the master; 0x34 */

            msg1.type = 0x1b;
            msg1.to = MAIN_ME->netId;
            msg1.fromId = -1;
            msg1.flags = 2;
            msg1.arg[0] = c->id;
            msg1.arg[1] = gm_EquipmentValue(c, c->level);
            cm_SendLongMessage(&msg1);
          }
        }
        if (ai_Chars[pl].kind == AICHAR_SPAWNED || ai_Chars[pl].kind == AICHAR_WORKER ||
            ai_Chars[pl].netId == -1) {
          cm_SendOwnership(c->id, MAIN_ME->netId, MAIN_ME->netId);
          cnt++;
          kind = bt->kind;
          if (kind != 0xd && kind != 0xc && kind != 0xb) {
            AIMSG
            msg2; /* 0x1b to the new owner, then a 0x31 for every character living there */
            int i;

            msg2.type = 0x1b;
            msg2.to = MAIN_ME->netId;
            msg2.fromId = -1;
            msg2.flags = 2;
            msg2.arg[0] = c->id;
            msg2.arg[1] = gm_EquipmentValue(c, c->level);
            cm_SendLongMessage(&msg2);
            cnt++;
            for (i = 0; i < 0x300; i++) {
              if (ai_Chars[i].bld == c) {
                memset(&msg2, 0, sizeof(msg2));
                msg2.type = 0x31;
                msg2.to = MAIN_ME->netId;
                msg2.fromId = c->id;
                msg2.flags = 1;
                msg2.time = ai_Time_rec;
                msg2.arg[0] = ai_Chars[i].netId;
                cm_SendLongMessage(&msg2);
                cnt++;
              }
            }
          }
        }
        if (util_Random(100) > 0x1e) {
          kind = bt->kind;
          if (kind != 0xd && kind != 0xc && kind != 0xb && kind != 0x10 &&
              (c->flags5a & 1) == 0 && kind != 10) {
            int d = util_Random(3) + 2;

            gm_ChangeBuildingState(c, -d);
            cnt++;
          }
        }
      }
    }
  }
  {
    int t = gm_TitleNumberGroup(ai_Chars[pl].jobId);

    if (t >= 2 && t <= 5)
      gm_HasBuilding(t);
  }
  p = gm_BuildQuery(1, 6);
  while (p != 0) {
    if (p->owner == pl) {
      ps = &ai_Chars[p->owner];
      if (ai_BTypesPtr[p->type].kind == 0x1e) {
        AICHAR *r = ahm_OwnerChar(p);

        if (r != 0) {
          cm_SendMoveGoodsUnchecked(r->netId, ps->netId, ai_OwnPlayer,
                                    ahm_ObjectValue(p));
          cnt++;
        }
      } else {
        int workers
            [0x26]; /* gm_ListWorkers's lists: [0] the number, [1 ..] and [0xd ..] the two job ranks, [0x19 ..] the others */

        if (gm_ListWorkers(p, workers) != 0) {
          int pass;
          int j;
          int k;

          for (pass = 0; pass < 2; pass++) {
            for (j = 0; j < 0xc; j++) {
              int wage = (int)(gm_JobWage(ps, p->type, -1, pass) *
                               (p->wageRate * 0.01));

              if (workers[1 + pass * 12 + j] != 0xffff) {
                AICHAR *q = &ai_Chars[workers[1 + pass * 12 + j]];
                signed char rel = 0;
                int m;

                if (q->scene == 0) {
                  if (q->bld2 != 0) {
                    o = gm_HomeObject(q->bld2);
                    if (o != 0 && o->objId != -1) {
                      cnt++;
                      gm_PlaceOnStage(q->netId, q->bld2->id, o->objId, 0, 0);
                    }
                  } else {
                    o = gm_BuildingMainObject(p);
                    if (o != 0 && o->objId != -1) {
                      cnt++;
                      gm_PlaceOnStage(q->netId, p->id, o->objId, 0, 0);
                    }
                  }
                } else
                  q->scene->flags.bytes.lo &= 0xfb;
                if (q->kind != AICHAR_UNDEAD)
                  cm_SendMoveGoodsUnchecked(
                      ai_Chars[workers[1 + pass * 12 + j]].netId,
                      ai_Chars[pl].netId, ai_OwnPlayer, wage);
                cnt++;
                if (p->wageRate < 100 && gm_Opinion(pl, q->id) > -0x78) {
                  m = (100 - p->wageRate) / 3;
                  if (m < 1)
                    m = 1;
                  rel = -(signed char)m;
                } else if (p->wageRate > 100 && gm_Opinion(pl, q->id) < 100) {
                  rel = 1;
                  m = (p->wageRate - 100) / 3;
                  if (m >= 1)
                    rel = (signed char)m;
                }
                if (p->workRate < 100 && gm_Opinion(pl, q->id) > -0x78) {
                  m = (p->workRate - 100) / 5;
                  if (m < 1)
                    m = 1;
                  rel += (signed char)m;
                } else if (p->workRate > 100 && gm_Opinion(pl, q->id) < 100) {
                  m = (100 - p->workRate) / 5;
                  if (m < 1)
                    m = 1;
                  rel -= (signed char)m;
                }
                if (rel != 0) {
                  cnt++;
                  cm_SendRelations(ai_Chars[pl].netId, q->netId, rel, 0);
                }
                cm_BeginFieldBlock(q, q->netId);
                cm_AddFieldDelta(4, 1, 0x19c, &wage);
                cm_SendFieldDeltas();
                cnt++;
                m = gm_Opinion(pl, q->id) + rel;
                if (m < -0x1a) {
                  if (-(int)(util_Random(0x4a)) < m) {
                    if (util_Random(100) > 0x32) {
                      AIMSG msg4; /* 0x33 */

                      memset(&msg4, 0, sizeof(msg4));
                      msg4.type = 0x33;
                      msg4.to = ai_Chars[pl].netId;
                      msg4.fromId = p->id;
                      msg4.time = ai_Time_rec;
                      msg4.flags = 1;
                      msg4.arg[0] = q->netId;
                      gm_AddTime(&msg4.time, util_Random(6) + 4, 0, 0);
                      cm_SendLongMessage(&msg4);
                    } else {
                      AIMSG msg1; /* 0x1b to the master; 0x34 */

                      memset(&msg1, 0, sizeof(msg1));
                      msg1.type = 0x34;
                      msg1.to = ai_Chars[pl].netId;
                      msg1.fromId = p->id;
                      msg1.time = ai_Time_rec;
                      msg1.flags = 1;
                      msg1.arg[0] = q->netId;
                      gm_AddTime(&msg1.time, util_Random(6) + 4, 0, 0);
                      cm_SendLongMessage(&msg1);
                    }
                    cnt++;
                  }
                  if (q->title == 2 || q->title == 1 || q->title == 0x13 ||
                      q->title == 0x14 || q->title == 0x10 || q->title == 0xf) {
                    char lower;

                    cm_BeginFieldBlock(q, q->netId);
                    lower = (char)(q->skills[2] * 0.9 + 0.5);
                    if (q->skills[2] > 42.0f)
                      cm_AddFieldDelta(1, 1, (char *)&q->skills[2] - cm_FieldObject,
                                       &lower);
                    lower = (char)(q->skills[3] * 0.9 + 0.5);
                    if (q->skills[3] > 42.0f)
                      cm_AddFieldDelta(1, 1, (char *)&q->skills[3] - cm_FieldObject,
                                       &lower);
                    cm_SendFieldDeltas();
                    cnt++;
                  }
                }
              }
            }
          }
          for (k = 0; k < 0xc; k++) {
            AICHAR *boss = &ai_Chars[p->owner];
            int wage2 =
                (int)(gm_JobWage(boss, p->type, -1, 0) * (p->wageRate * 0.01));
            int w = workers[0x19 + k];

            if (w != 0xffff) {
              AICHAR *q = &ai_Chars[w];

              cm_SendMoveGoodsUnchecked(ai_Chars[w].netId, ai_Chars[pl].netId,
                                        ai_OwnPlayer, wage2);
              cm_BeginFieldBlock(q, q->netId);
              cm_AddFieldDelta(4, 1, 0x19c, &wage2);
              cm_SendFieldDeltas();
              cnt += 2;
            }
          }
        }
      }
    }
    p = gm_BuildNext();
  }
  if (cnt > 0x20) {
    cm_PumpSends();
    Sleep(0x14);
    cnt = 0;
  }
  p = gm_BuildQuery(1, 4, pl);
  while (p != 0) {
    if (gm_BuildingBalance(p, pl, sum) != 0) {
      int v;

      if (sum[0xc] != 0 && (o = gm_Query(p->objList, 2, 6, 0, 0xe8)) != 0 &&
          (v = gm_SumListAmounts(o->list, ai_OwnPlayer)) > 0) {
        cnt++;
        cm_SendMoveGoods(ai_Chars[p->owner].netId, o->objId, ai_OwnPlayer, v);
      }
      if (sum[0xf] != 0 && (o = gm_Query(p->objList, 1, 0, 0xf0)) != 0 &&
          (v = gm_SumListAmounts(o->list, ai_OwnPlayer)) > 0) {
        cnt++;
        cm_SendMoveGoods(ai_Chars[p->owner].netId, o->objId, ai_OwnPlayer, v);
      }
    }
    p = gm_BuildNext();
    if (cnt > 0x20) {
      cm_PumpSends();
      Sleep(0x14);
      cnt = 0;
    }
  }
}

/* the port's: a pause between the master's day steps, which the original gave a second's tenth (sv_PumpNet, Sleep) to
   bring the answers to its sends in, so that the next step reads their changes. Inside the turns they come with the
   next turn: it waits for them, drawing the frames of the sync wait before */
static void main_DayStep(void) {
  if (netrec_Budgeted()) {
    cm_AwaitSent(SV_FRAME_ROUND_WAIT);
    return;
  }
  sv_PumpNet();
  Sleep(100);
}

/* the port's (docs/simulation.md, the day's turn): every machine's barrier after a part of the day master's steps; each
   machine's own sync comes back at the same turn's start once every machine still playing sent one, and runs turn
   there (cm.c CMSYS_SYNC) */
static void main_AwaitDayTurn(void (*turn)(void)) {
  int w;

  w = cm_SendDayBarrier(turn);
  cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT);
}

/* 0x53b2e0, starts the player's round: dumps every character and clears its round flags, takes the kind 6 one as the player, a random CD check loop (main_CheckCD, text 0x79), the parties, the round intro page, the alchemists' plants and the kind 7 buildings, then the daily steps of the world (each followed by sv_PumpNet / Sleep(100), main_SettleRound for every living character) or only the income histories when this machine is not the master; the goal fanfare and the outro, the yearly history.
   The port's: the worth mood, the incomes and their histories, the upkeep, the wages, the town's daily affairs of
   the daily event checks, the citizens' flags, the statistics and the relations run in the day's turn on every
   machine (main_DayIncomesTurn, main_DayTurn), at two barriers among the master's steps */
void main_BeginPlayerRound(void) {
  int cur = -1;
  int sv = snd_AmbientOn;
  int i, w;
  AIBLD *b;
  AIBTYPE *bt;
  GMDATE date;
  ORDMSGREC rec;
  char buf[256];

  ord_CountGridObjects();
  for (i = 0; i < 0x300; i++) {
    ai_DebugDumpPerson(&ai_Chars[i]);
    ai_Chars[i].flags1c8 &= 0xe0874703;
    ai_Chars[i].flags1cc &= 0x3d31ffc7;
    if (ai_Chars[i].kind == AICHAR_PLAYER)
      cur = i;
  }
  ai_PlayerId = (unsigned short)cur;
  he_RunEveryFrameEvents();
  if ((ai_GameFlags & GAME_NETWORK) == 0 && util_Random(10) > 6 && main_CheckCD() != 1) {
    do {
      d2_CutsceneActive = 0;
      sv_FrameMask = 0x24087;
      txt_Format(buf, TXT_FEEDBACK_KEINE_CD);
      if (sv_MessageBox((intptr_t)buf, 1) == 0) {
        ai_GameOver = 1;
        sv_PopTo(main_GameLoop);
        return;
      }
      d2_DrawAll();
      Sleep(1000);
    } while (main_CheckCD() != 1);
  }
  sv_FrameMask = 0x24087;
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    sv_NetworkSyncWait(0x24087);
  cm_ResetCutInfos(0);
  if (ai_RunPendingParties(cur) != 0 && main_GfxOn != 0) {
    d2_rRectDirty.right = 0;
    d2_rRectDirty.left = d2_ScreenWidth;
    d2_rRectDirty.top = 0;
    d2_rRectDirty.bottom = d2_ScreenHVar;
    d2_ClearSurface(d2_ScreenSurf);
    d2_ShowPicture(0x79d);
  }
  he_AgeCarryRecs();
  he_CountDownApEvents();
  if (main_GfxOn != 0) {
    w = d2_OpenForm(0, 0, "Runden\\Spielerrunde_Beginn_NEU");
    d2_PlaceMainWindow(w, 3);
    d2_SetForm(w, 1);
    io_PrintText(TXT_BUTTON_WEITER);
    gm_ClockToDate(&ai_Time_rec, &date);
    d2_SetForm(w, 0);
    d2_CloseView(w);
  }
  b = gm_BuildQuery(1, 6);
  while (b != 0) {
    bt = &ai_BTypesPtr[b->type];
    if (b->type == 0x1e) {
      i = init_BuildingSceneUniverse(b);
      if (i != -1) {
        int scene = d3_CurrentScene;

        d3if_SelectScene(init_BuildingUniverse[ai_BTypesPtr[b->type].kind], 1);
        d3_InflateScene(3);
        veg_GrowPlants(b->plants);
        d3_DeflateScene(3);
        d3if_SelectScene(scene, 1);
      }
    } else if (bt->kind == 7)
      b->daySum = 0;
    b = gm_BuildNext();
  }
  gm_UpdatePlayers();
  ord_AppendStatisticsRound();
  if ((cm_NetFlags & CM_NET_MASTER) != 0) {
    gv_SendCrimes();
    main_DayStep();
    for (i = 0; i < 0x300; i++) {
      if (ai_Chars[i].id != 0xffff && ai_Chars[i].health != 0)
        main_SettleRound((unsigned short)i);
    }
    main_DayStep();
    gm_DailyCharacters();
    main_DayStep();
  }
  main_AwaitDayTurn(main_DayIncomesTurn);
  if ((cm_NetFlags & CM_NET_MASTER) != 0) {
    amt_CheckOffices();
    main_DayStep();
    he_DailyEventChecks();
    main_Nothing();
    main_DayStep();
    gv_CheckRankUps();
    main_DayStep();
    ord_GetMessageRecord(&rec);
    if (rec.enabled == -1)
      ord_InitMessageRecord(1, 1.0f, 0.5f,
                            (float)(10.0 - (4 - ai_Difficulty) * 2.5));
    else
      ord_UpdateMessageEvent();
    he_SpawnFounders();
    main_DayStep();
    hmt_FillCouncils();
    /* the councils' last sends arrive before the barrier: a sync's answer can come ahead of a batch */
    main_DayStep();
  }
  main_AwaitDayTurn(main_DayTurn);
  for (i = 0; i < 0x300; i++)
    ai_Chars[i].goodsMask = 0;
  if (main_GfxOn != 0) {
    if (main_GameEnded != 0 && (ai_GameFlags & GAME_NETWORK) == 0) {
      w = sv_CreateScrollForm();
      d2_SetForm(w, 2);
      io_PrintText(TXT_BUTTON_WEITER);
      d2_SetForm(w, 1);
      io_PrintText(TXT_MISSION_END_ZEITLIMIT, ai_PlayerId, ai_PlayerId);
      snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftLang", -1, 0);
      i = sv_RunFrame(main_BeginPlayerRound, 0x66087);
      while (i != 0) {
        if (d2_ClickId == D2CLICK_TEXT)
          sv_PopRequest = 1;
        i = sv_RunFrame(main_BeginPlayerRound, 0x66087);
      }
      d2_CloseView(w);
      main_PlayOutro();
      ai_GameOver = 1;
    }
    if (main_GfxOn != 0 && ai_GameOver == 0) {
      if ((cm_NetFlags & CM_NET_MASTER) == 0)
        hst_YearlyHistory(0);
      else
        hst_YearlyHistory(1);
    }
  }
  if ((cm_NetFlags & CM_NET_MASTER) != 0)
    main_UpdateFigures();
  snd_AmbientOn = (unsigned char)sv;
}

/* 0x53b830, the CD check: returns 1 (the retry loops of main_BeginPlayerRound and main_GameLoop wait for 1; this build always passes).
   static in the original (main.h declares it extern): the exe keeps this `mov eax,1; ret` beside the identical ai_AlwaysTrue (0x4a8c10), and LINK /OPT:ICF never folds a
   static COMDAT (an external one would fold into another unit's copy) */

int main_CheckCD(void) { return 1; }
/* 0x53b840, creates the player character from the profile (cm_SendCreateNamedCharacter) and its parents, the start couple (cm_SendCreateCharacter, mother with the female flag): random first names (TXT_FRAUENNAMEN_DEUTSCH / TXT_MAENNERNAMEN_DEUTSCH), the father the profile's family name, the player's number and coat, the family links (spouse, parents, child), the model, love 0x7f between all three, 16000 .. 32352 money for each parent, the profile's mission and talents */

void main_CreateStartCouple(void) {
  AICHAR *a, *mother, *father;
  int h1, h2;
  char *d, *t;
  int k;
  char c;

  ai_ClearMissions();
  if (init_PlayerProfileData.status != 0) {
    cm_BeginSendGroup();
    h1 = cm_SendCreateNamedCharacter(
        -1, -1, 0x10, init_PlayerProfileData.job, init_PlayerProfileData.coat,
        init_PlayerProfileData.sex, init_PlayerProfileData.faith,
        init_PlayerProfileData.firstName, init_PlayerProfileData.familyName);
    cm_EndSendGroup();
    while (cm_SendGroupState() == 0)
      sv_PumpNet();
    a = (AICHAR *)cm_GetSlotValue(h1);
    cm_BeginSendGroup();
    h1 = cm_SendCreateCharacter(9, -1, -1, util_Random(4) + 0x20, -1,
                                init_PlayerProfileData.tool2, 0, 1);
    h2 = cm_SendCreateCharacter(9, -1, -1, util_Random(4) + 0x20, -1,
                                init_PlayerProfileData.tool1, 0, 0);
    cm_EndSendGroup();
    while (cm_SendGroupState() == 0)
      sv_PumpNet();
    mother = (AICHAR *)cm_GetSlotValue(h1);
    father = (AICHAR *)cm_GetSlotValue(h2);
    strncpy(father->family, init_PlayerProfileData.familyName, 0x10);
    mother->w050 = a->w050;
    mother->ref54 = a->ref54;
    mother->relatives[3] = a->netId;
    t = txt_Ptrs[TXT_FRAUENNAMEN_DEUTSCH + util_Random(0x70)];
    d = mother->first;
    do {
      c = *t++;
      *d++ = c;
    } while (c != 0);
    gm_CharNameRecord(mother->id);
    father->w050 = a->w050;
    father->ref54 = a->ref54;
    father->relatives[3] = a->netId;
    t = txt_Ptrs[TXT_MAENNERNAMEN_DEUTSCH + util_Random(0xbf)];
    d = father->first;
    do {
      c = *t++;
      *d++ = c;
    } while (c != 0);
    gm_CharNameRecord(father->id);
    mother->relatives[0] = father->netId;
    father->relatives[0] = mother->netId;
    a->relatives[1] = father->netId;
    a->relatives[2] = mother->netId;
    mother->relatives[3] = a->netId;
    father->relatives[3] = a->netId;
    strcpy(a->ownName, init_PlayerProfileData.model);
    a->picture = init_PlayerProfileData.modelId;
    cm_SendRelations(a->netId, father->netId, 0x7f, 0);
    cm_SendRelations(father->netId, a->netId, 0x7f, 0);
    cm_SendRelations(a->netId, mother->netId, 0x7f, 0);
    cm_SendRelations(mother->netId, a->netId, 0x7f, 0);
    cm_SendRelations(father->netId, mother->netId, 0x7f, 0);
    cm_SendRelations(mother->netId, father->netId, 0x7f, 0);
    cm_SendMoveGoods(father->netId, -1, ai_OwnPlayer,
                     (util_Random(0x200) + 500) * 0x20);
    cm_SendMoveGoods(mother->netId, -1, ai_OwnPlayer,
                     (util_Random(0x200) + 500) * 0x20);
    if (ai_MissionMode > -1)
      ai_NewMission(a->netId, init_PlayerProfileData.mission, 0);
    for (k = 0; k < 5; k++)
      a->skills[k] = init_PlayerProfileData.talents[k];
  }
}

/* the port's: the joined host's address, main_NetHost as typed ("host", "host:port", "[IPv6]:port"; lnk.h
   lnk_ParseAddress) into host (MAIN_HOST_LEN bytes) and port, the port the game's own when it names none */
#define MAIN_HOST_LEN 0x80
static void main_JoinAddress(char *host, int *port) {
  *port = ls_stPathSave.port;
  if (!lnk_ParseAddress(main_NetHost, host, MAIN_HOST_LEN, port))
    snprintf(host, MAIN_HOST_LEN, "%s", main_NetHost);
}

/* the port's: the game record of a join by address (IP= on the command line, the search window's direct join: no
   list entry filled cm_GameNet). Without it the lobby takes the game for 0 players, finds them all ready at once
   and leaves before it is shown; the client then waits for a save game that never comes. The host's server
   answers a query on the game port with the record its announcements carry (lnk.h lnk_Query), across the internet
   too, where no announcement comes; until MAIN_FIND_GAME_MS passed, as a host's server may not run yet (a busy PC).
   Without an answer, one scan of the LAN's announcements as the search window's (udp_FindServers): the one of host
   and port, else the only one found on the port. The port too, as the record carries it (NETHDR.port): two games
   hosted on one PC (netsim's runs from two checkouts) announce from the same address on their own ports. A saved
   game is joined with this machine's save (main_JoinSaved). */
#define MAIN_FIND_GAME_MS 20000
#define MAIN_RECORD_MAX 0x100
static void main_FindDirectGame(const char *host, int port) {
  UDPSERVER recs[8];
  char record[MAIN_RECORD_MAX];
  int n, i, on_port, pick = -1;

  n = lnk_Query(host, port, MAIN_FIND_GAME_MS / sdl3_TimeScale, record, sizeof(record));
  if (n > 0 && udp_TakeRecord(record, n, host, &recs[0])) {
    pick = 0;
    netsum_Trace("join: the host %s:%d answered", host, port);
  } else {
    /* the host announces every 3 s, TIMESCALE times as often (src/zig/server/session.zig announce_ms) */
    n = udp_FindServers(UDP_PORT, (UDP_SCAN_MS + 1000) / sdl3_TimeScale, recs, 8);
    on_port = 0;
    for (i = 0; i < n; i++) {
      if ((unsigned short)recs[i].info.game.port != (unsigned short)port)
        continue;
      if (strcmp(recs[i].ip, host) == 0)
        pick = i;
      on_port++;
    }
    /* a host typed by name, or this PC's own games, whose announcements come from its LAN address */
    for (i = 0; pick < 0 && on_port == 1 && i < n; i++) {
      if ((unsigned short)recs[i].info.game.port == (unsigned short)port)
        pick = i;
    }
    netsum_Trace("join: the host %s:%d did not answer, %d announcement(s)", host, port, n);
  }
  if (pick >= 0)
    memcpy(&cm_GameNet, &recs[pick], sizeof(cm_GameNet));
  /* a saved game (HOSTLOAD=) is joined as the menu's search joins it: not a new game, with this machine's save */
  if (pick >= 0 && recs[pick].flags == UDP_GAME_SAVED) {
    ai_GameFlags &= ~GAME_NEW;
    main_JoinSaved(&recs[pick]);
  }
  netsum_Trace("join: took %d (%s, %d players)", pick, pick >= 0 ? recs[pick].ip : "-", cm_GameNet.info.game.players);
}

/* 0x53bb20, the main game loop of the process (the dialog callback of the process level, `ctl` = 0 on the first
   call): the start-up / load of the game by the mode flags ai_GameFlags (1 new game, 2 load, 4 network, 0x10 the
   network host with the CD check and the server (srv_Start), 0x40 join, 0x80 the tutorial),
   then the round loop: one player at a time (ai_PlayerId) the day change main_EndRound, the events, the autosave,
   the rest of the day and the report main_RoundReport, the night, the office elections (a kind 1 party) and the
   start of the next round main_BeginPlayerRound, until the game is over (ai_GameOver) or 800 rounds; a network
   game ends with the network error / player left message */
void main_GameLoop(int ctl) {
  int iv, i, n, w, len;
  char *text;
  union { /* one buffer: the CD prompt's text, the tutorial message, the autosave request */
    char text[0x100];
    AIMSG msg;
    CMQUICKSAVE save;
  } m;
  AITIME ck;
  AITIME night;
  struct
  { /* the 0x7c bytes of data cm_SendExSysMessage copies: message 3 carries the time; the port's: then a loaded
       single player game's place in its minute (CMSYS_CLOCK_UNITS), 0 the minute's start */
    AITIME time;
    char pad[CMSYS_CLOCK_UNITS * sizeof(int) - sizeof(AITIME)];
    int units;
    int rest[CMSYS_ARGS - CMSYS_CLOCK_UNITS - 1];
  } clk;
  char ap[0x104], ab[0x104];
  char host[MAIN_HOST_LEN]; /* the port's: main_NetHost without its port (main_JoinAddress) */
  int port;
  G28REC party;
  FILE *sav, *bak;
  void *data;
  AIBLD *bld;
  AIOBJ *inst;

  if ((ai_GameFlags & GAME_NEW) != 0 && ctl == 0)
    amt_InitTable();
  if ((ai_GameFlags & GAME_NETWORK) != 0) {
    w = -1;
    hst_SetTextsOn(0);
    if ((ai_GameFlags & GAME_HOST) != 0 && !netrec_Replaying()) { /* the port's: a replay has no server */
      /* the host: the CD, the server, the udp socket */
      iv = main_CheckCD();
      netsum_Trace("host: cd check %d", iv);
      if (iv != 1) {
        while (1) {
          sv_FrameMask = 0x24087;
          txt_Format(m.text, TXT_FEEDBACK_KEINE_CD);
          iv = sv_MessageBox((intptr_t)m.text, 1);
          if (iv == 0)
            break;
          d2_DrawAll();
          Sleep(1000);
        }
        ai_GameOver = 1;
        ai_LeaveGame = 0;
        return;
      }
      /* the port's: the server is linked in (srv.h), where the original loaded game.ini's [Network] Server DLL and
         called its Init, then slept 2.5 s for the DLL's thread to open the listener; srv_Start opens it before it
         returns, so the connection below finds it at once */
      w = d2_OpenForm(0, 0, "misc\\Messagebox_NONE_PERGA");
      d2_CentreViewWindows(w);
      io_PrintText(TXT_NETWORK_START);
      sv_RunFrame(0, 0x24087);
      /* the port's: the router forwards the game port while the server runs ([Network] UPnP, default on); the
         turns in flight are the host's [Network] Lookahead, in ms */
      iv = srv_Start(&ls_stPathSave.net, GetPrivateProfileIntA("Network", "UPnP", 1, ai_OptionsFileArray),
                     GetPrivateProfileIntA("Network", "Lookahead", SRV_LOOKAHEAD_DEFAULT, ai_OptionsFileArray));
      netsum_Trace("host: server start %d (%d players, %s)", iv, ls_stPathSave.net.players, ls_stPathSave.net.name);
      if (iv == 0) {
        sv_FrameMask = 0x66087;
        d2_CloseView(w);
        sv_MessageBox((intptr_t)txt_Ptrs[TXT_OPTIONEN_NETZWERK_KEIN_SERVER],
                      0x100);
        ai_GameOver = 1;
        ai_LeaveGame = 0;
        return;
      }
      udp_Init(0x3039);
      main_UdpOpen = 1;
    }
    main_JoinAddress(host, &port);
    if ((ai_GameFlags & GAME_HOST) == 0 && cm_GameNet.flags == 0)
      main_FindDirectGame(host, port); /* the port's: a join by address has no game record from the menu */
    netsum_Trace("connects to %s:%d", host, port);
    net_Connect(host, port);
    netsum_Trace("connected (%d)", NET_ONLINE());
    d2_CloseView(w);
  } else {
    /* the port's: single player connects to a session core of its own, in process, and runs the network game's path
       (docs/network.md, the in-process transport), where the original ran offline: its sends went straight into
       its receive list (cm_FlushSendQueue) and its clock was the frames' own (sv_RunFrame's time sends). The session
       ORs in its start flags. One player: a loaded game keeps the count of the game before (a network game's), by
       which the AI gates (0x47e840, 0x47e7f0) would share the characters out */
    cm_NetFlags = 0;
    ai_NumPlayers = 1;
    netrec_SoloStart(ai_CityName, (ai_GameFlags & GAME_LOADED) != 0 ? main_NetSaveName_str : 0);
    net_ConnectSolo();
    if (NET_OFFLINE()) {
      err_Message("main_GameLoop(): no session for single player");
      ai_GameOver = 1;
      ai_LeaveGame = 0;
      return;
    }
    iv = main_CheckCD();
    if (iv != 1) {
      while (1) {
        d2_CutsceneActive = 0;
        sv_FrameMask = 0x24087;
        txt_Format(m.text, TXT_FEEDBACK_KEINE_CD);
        iv = sv_MessageBox((intptr_t)m.text, 1);
        if (iv == 0)
          break;
        d2_CutsceneActive = 1;
        d2_DrawAll();
        Sleep(1000);
      }
      ai_GameOver = 1;
      ai_LeaveGame = 0;
      return;
    }
  }
  ai_InitStates();
  if ((ai_GameFlags & (GAME_NETWORK | GAME_NETSAVED)) != 0 && cm_HelloOtherVersion) {
    /* the port's: the session refused this game for another build or other game data than the host's (ver.h);
       without the message the lobby would close at once on the closed connection */
    d2_CutsceneActive = 0;
    sv_MessageBox((intptr_t)"$3AThe host runs another build of the game or other game data. This game cannot "
                            "join.$2A%ia[Okay]",
                  0);
    ai_LeaveGame = 0;
    ai_GameOver = 1;
    return;
  }
  if ((ai_GameFlags & (GAME_NETWORK | GAME_NETSAVED)) != 0) {
    d2_CutsceneActive = 0;
    /* the port's: the session flags cleared before the lobby, not after it in init_StartNetworkGame /
       init_JoinNetworkGame: the server's flags may arrive while the lobby is still open */
    cm_NetFlags = 0;
    netsum_Trace("lobby: opens (game for %d players)", cm_GameNet.info.game.players);
    iv = lobby_Screen();
    netsum_Trace("lobby: closed (%d)", iv);
    if (iv != 0) {
      /* the host's server, as the original's FreeLibrary: after 1 s, in which the server takes the host's LEAVE and
         ends itself */
      if ((ai_GameFlags & GAME_HOST) != 0 && !netrec_Replaying()) {
        Sleep(1000);
        srv_Stop();
      }
      ai_LeaveGame = 0;
      ai_GameOver = 1;
      return;
    }
  }
  d2_CutsceneActive = 1;
  main_LoadingScreen();
  d2_SetForm(init_StatusForm, 1);
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    main_SetLoadProgress((int)txt_Ptrs[TXT_OPTIONEN_NETZWERK_WARTEN], 5);
  else
    main_SetLoadProgress((int)txt_Ptrs[TXT_LADETEXT + 2], 5);
  sv_PumpMessages();
  main_SetLoadProgress((int)txt_Ptrs[TXT_LADETEXT + 1], 5);
  main_StartGame();
  if ((ai_GameFlags & GAME_NEW) != 0 && main_StartCoupleOn != 0)
    main_CreateStartCouple();
  main_SetLoadProgress(0, 10);
  if ((ai_GameFlags & (GAME_NEW | GAME_NETSAVED)) != 0) {
    if ((ai_GameFlags & GAME_NETWORK) == 0) {
      sprintf(ap, "%s/%s.cty", main_CitiesDir, ai_CityName);
      if (ls_LoadGame(ap, 2) == 0) {
        main_Exit();
        return;
      }
      main_CreateStartCouple();
      init_SetupNewGame(ai_OwnPlayer);
      init_LocalData();
      init_FillMarkets(ai_OwnPlayer);
      main_SetLoadProgress(0, 100);
      main_SetLoadProgress(0, 100);
      if (init_BonusStart != 0)
        init_GiveFirstPlayerBuildings();
    } else if (NET_ONLINE()) {
      if ((ai_GameFlags & GAME_NETSAVED) != 0) {
        init_JoinNetworkGame((int)ls_stPathSave.net.save);
        ai_Difficulty = 2;
      } else {
        init_StartNetworkGame(main_NetSaveName_str);
        ai_Difficulty = 2;
      }
    } else {
      sv_MessageBox((intptr_t)txt_Ptrs[TXT_OPTIONEN_NETZWERK_KEIN_SERVER + 1],
                    0);
      main_EndGame();
      main_CloseLoadingScreen();
      return;
    }
  } else if ((ai_GameFlags & GAME_NETSAVED) != 0) {
    ai_Difficulty = 2;
    if (NET_ONLINE())
      init_JoinNetworkGame((int)main_NetSaveName_str);
    else {
      sv_MessageBox((intptr_t)txt_Ptrs[TXT_OPTIONEN_NETZWERK_KEIN_SERVER + 1],
                    0);
      main_EndGame();
      main_CloseLoadingScreen();
      return;
    }
  } else if ((ai_GameFlags & GAME_LOADED) != 0) {
    unsigned char *recorded;
    unsigned int len;

    ai_Difficulty = ai_GamePanel.byte[2];
    recorded = netrec_Save(&len); /* the port's: a replay loads the recorded save (netrec.h) */
    if ((recorded != 0 ? ls_LoadGameMemory(recorded, len) : ls_LoadGame(main_NetSaveName_str, 1)) == 0) {
      sv_FrameMask = 0x46086;
      sv_MessageBox((intptr_t)txt_Ptrs[TXT_OPTIONEN_LOAD_GAME_FALSCHE_VERSION],
                    0);
      ai_GameOver = 1;
      main_EndGame();
      main_CloseLoadingScreen();
      return;
    }
    sv_FillDayPhases(&ai_Time_rec);
    sv_SeasonState = sv_ClockSeason(&ai_Time_rec);
  }
  init_LoadTypeBScene();
  if ((ai_GameFlags & GAME_NEW) != 0) {
    if ((ai_GameFlags & GAME_NETWORK) == 0) {
      /* a new single player game: the clock to 6:00, the start money of the players */
      memset(&clk, 0, sizeof(clk));
      clk.time.year = 0;
      gm_SetTime(&clk.time, 6, 0, 0);
      w = cm_SendExSysMessage(CMSYS_CLOCK, &clk.time);
      iv = cm_GetSlotState(w);
      while (iv == CM_SLOT_PENDING) {
        sv_PumpNet();
        iv = cm_GetSlotState(w);
      }
      if (main_MoneyCheat != 0)
        iv = 750000;
      else
        iv = (5 - ai_Difficulty) * 0xfa;
      for (i = 0; i < 0x300; i++) {
        if (ai_Chars[i].health != 0 &&
            AICHAR_IS_HUMAN(ai_Chars[i].kind))
          cm_SendMoveGoods(ai_Chars[i].netId, -1, ai_OwnPlayer,
                           gm_PlayerFactor(iv, ai_OwnPlayer));
      }
    }
    if ((ai_GameFlags & GAME_NEW) != 0)
      hst_LoadPlayerTexts();
  }
  sv_PumpMessages();
  ai_LoadTownMap();
  sv_PumpMessages();
  main_CloseLoadingScreen();
  d2_CutsceneActive = 0;
  w = sv_PanelImage();
  sv_BuildScreenLayout(w);
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  if ((ai_GameFlags & GAME_NEW) != 0 && (ai_GameFlags & GAME_NETSAVED) == 0) {
    init_PrepareTownScene();
    init_RecreateQuadTree();
    ai_BookmarksPreset();
  }
  ai_ApplyOptions();
  d3_SetViewport((float)(sv_ViewRectRight - sv_ViewRectLeft),
                 (float)(sv_ViewRectBottom - sv_ViewRectTop),
                 (float)sv_ViewRectLeft, (float)sv_ViewRectTop, d3_fZNear,
                 d3_flFarZ, d3_ScaleXVal, d2_ScreenWidth, d2_ScreenHVar);
  /* a loaded game: the weather, and the view at the building / object the save was made at */
  if ((ai_GameFlags & GAME_LOADED) != 0 &&
      (sv_SetupWeather(&ai_Time_rec, 0), ls_LoadedHeader.startBuilding != -1)) {
    bld = gm_FindBuildingById(ls_LoadedHeader.startBuilding);
    inst = gm_FindObjectInst(ls_LoadedHeader.startObject);
    ai_FrameWait = 2;
    if (bld != 0 && inst != 0) {
      init_LoadObjectScene(inst->id);
      sv_SelectPanelObject(bld, inst->objId, "");
    } else {
      init_LoadBuildingScene(bld->type);
      sv_SelectPanelObject(bld, -1, "");
    }
  }
  while (ai_PlayerId < 0x300 && ai_GameOver == 0 &&
         ai_Chars[ai_PlayerId].kind != AICHAR_PLAYER)
    ai_PlayerId++;
  if ((ai_GameFlags & GAME_TUTORIAL) != 0) {
    ai_TutorialStart();
    memset(&m.msg, 0, sizeof(m.msg));
    m.msg.type = 0x87;
    m.msg.fromId = -1;
    m.msg.flags = 9;
    m.msg.to = ai_Chars[ai_PlayerId].netId;
    cm_SendLongMessage(&m.msg);
  }
  /* the port's LOCKSTEP: the town is loaded; from here on the game runs in the server's turns, the start and the day
     ends too, single player's included (docs/network.md, the lockstep clock) */
  netrec_EnterTurns();
  main_RoundBegun = 0;
  /* the rounds */
  while (ai_GameOver == 0 && (iv = sv_RunFrame(main_GameLoop, 0x20007)) != 0 &&
         main_Round < 800) {
    ai_CurrentPlayer = 0;
    if ((ai_GameFlags & (GAME_LOADED | GAME_NETSAVED)) == 0) {
      ai_PlayerId = 0;
      ai_CurrentPlayer = 0;
      /* the port's: begun at the day end's message, unless the day ended without one (single player's advance) */
      if (!main_RoundBegun)
        main_RundenBeginn();
      main_RoundBegun = 0;
    } else {
      for (i = 0; i < ai_PlayerId; i++) {
        if (ai_Chars[i].kind == AICHAR_PLAYER)
          ai_CurrentPlayer++;
      }
    }
    while (ai_PlayerId < 0x300 && ai_GameOver == 0 &&
           ai_Chars[ai_PlayerId].kind != AICHAR_PLAYER)
      ai_PlayerId++;
    if (ai_Chars[ai_PlayerId].kind == AICHAR_PLAYER) {
      if ((ai_GameFlags & (GAME_LOADED | GAME_NETWORK | GAME_NETSAVED)) == 0) {
        memset(&clk, 0, sizeof(clk));
        clk.time = ai_Time_rec;
        gm_SetTime(&clk.time, 6, 0, 0);
        w = cm_SendExSysMessage(CMSYS_CLOCK, &clk.time);
        /* the port's: inside the turns (single player on its session) the wait draws frames (cm_AwaitSlot) */
        iv = cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT);
      }
      if ((ai_GameFlags & (GAME_LOADED | GAME_NETSAVED)) == 0) {
        main_EndRound();
      } else {
        init_AfterTownLoad();
        sv_RedrawScreen();
        if ((ai_GameFlags & GAME_NETWORK) != 0) {
          cm_SendExSysMessage(CMSYS_END_ROUND, 0);
          if ((ai_GameFlags & GAME_NETWORK) != 0)
            sv_NetworkSyncWait(0x67fff);
        } else {
          /* the port's: single player's session takes the loaded game's clock and starts it at its END_ROUND, as a
             network game's server reads the clock from the save and waits for every END_ROUND */
          memset(&clk, 0, sizeof(clk));
          clk.time = ai_Time_rec;
          clk.units = (int)netrec_MinuteUnits();
          cm_SendExSysMessage(CMSYS_CLOCK, &clk.time);
          cm_SendExSysMessage(CMSYS_END_ROUND, 0);
        }
      }
      /* the autosave: the old one is kept as autosave.bak; a network host asks the clients for theirs */
      if ((ai_GameFlags & (GAME_LOADED | GAME_NETSAVED)) == 0 && main_AutoSaveOn != 0 &&
          ai_GameOver == 0 && (ai_GameFlags & GAME_TUTORIAL) == 0) {
        ls_SaveSlot = 0;
        if ((ai_GameFlags & GAME_NETWORK) == 0) {
          sprintf(ap, "%s\\gamedata\\saves\\autosave.sav", main_GfxPath);
          sav = fopen(ap, "rb");
          if (sav != 0) {
            sprintf(ab, "%s\\gamedata\\saves\\autosave.bak", main_GfxPath);
            fseek(sav, 0, 2);
            len = ftell(sav);
            fseek(sav, 0, 0);
            data = mem_Alloc(len, "tmp");
            bak = fopen(ab, "wb");
            if (data != 0) {
              if (bak != 0) {
                fread(data, len, 1, sav);
                fwrite(data, len, 1, bak);
                fclose(bak);
              }
              mem_Free(data);
            }
            fclose(sav);
          }
          sprintf(ap, "%s/standard.scr", main_CitiesDir);
          ai_LoadScreenImage(ap);
          ls_SaveGame("Gamedata\\Saves\\Autosave.SAV", "Autosave", 1);
        } else if ((ai_GameFlags & GAME_HOST) != 0) {
          memset(&m.save, 0, sizeof(m.save));
          m.save.slot = 0;
          strcpy(m.save.name, "AUTOSAVE");
          w = cm_SendExSysMessage(CMSYS_SAVE_REQUEST, &m.save);
          iv = cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT);
        }
      }
      he_ShowEventBar(ai_PlayerId);
      cm_DayEndRequest = 0;
      main_DayEnding = 0;
      ai_GameFrame();
      if (ai_GameOver == 0) {
        /* the rest of the day in half hours to 23:00, then the report */
        sv_SetClockOff(1);
        if ((ai_GameFlags & GAME_SINGLE) == 0) {
          ck = ai_Time_rec;
          while (ck.hour < 0x17) {
            gm_AddTime(&ck, 0, 0x1e, 0);
            w = cm_SendTime(&ck);
            cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT);
          }
        }
        main_RoundReport();
        if (ai_GameOver == 0 && ai_LeaveGame == 0)
          ai_GameFlags &= ~(GAME_LOADED | GAME_NETSAVED);
      }
      ai_CurrentPlayer++;
    }
    if (ai_GameOver == 0) {
      /* the port's: single player's own day end on its session too (GAME_SOLO): its clock goes to the next day's
         6:00 here, before the elections and the day's steps, which a network game runs at the old day's 23:00 until
         its server's next minute; the session's clock follows the times sent */
      if (GAME_SOLO()) {
        /* alone: the night to 23:00, then the next day 6:00 */
        sv_SetClockOff(1);
        night = ai_Time_rec;
        while (night.hour < 0x17) {
          gm_AddTime(&night, 0, 0x1e, 0);
          w = cm_SendTime(&night);
          cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT); /* the port's: frames inside the turns */
        }
        gm_AddTime(&night, 0x18, 0, 0);
        gm_SetTime(&night, 6, 0, 0);
        cm_SendTime(&night);
        sv_SetClockOff(0);
      }
      if ((cm_NetFlags & CM_NET_MASTER) != 0) {
        /* the office elections: a party (kind 1) of every player (the host the kind 6 one) */
        if (amt_CheckOfficeColumns() != 0) {
          memset(&party, 0, sizeof(party));
          n = 0;
          for (i = 0; i < 0x300; i++) {
            if (ai_Chars[i].kind == AICHAR_PLAYER) {
              party.host = ai_Chars[i].netId;
              party.members[n] = ai_Chars[i].netId;
              n++;
            } else if (ai_Chars[i].kind == AICHAR_NETPLAYER) {
              party.members[n] = ai_Chars[i].netId;
              n++;
            }
          }
          party.used = (unsigned char)n;
          sv_FrameMask = 0x24087;
          party.kind = 1;
          party.flags = 0x61;
          party.thing = -1;
          party.time = ai_Time_rec;
          w = cm_SendNewParty(&party);
          iv = cm_AwaitSlot(w, SV_FRAME_ROUND_WAIT);
        } else {
          amt_UpdateOffices();
        }
      }
      if ((ai_GameFlags & GAME_NETWORK) != 0)
        sv_NetworkSyncWait(0x24087);
      main_BeginPlayerRound();
    }
    main_Round++;
  }
  netsum_Trace("game: ends (over %d, leave %d, frame %d, round %d, online %d, player %d kind %d, left %d)", ai_GameOver,
               ai_LeaveGame, iv, main_Round, NET_ONLINE(), ai_PlayerId,
               ai_PlayerId < 0x300 ? ai_Chars[ai_PlayerId].kind : -1, cm_LeftPlayerId);
  /* a network game ends with the reason */
  if ((ai_GameFlags & GAME_NETWORK) != 0) {
    if (cm_LeftPlayerId != -1) {
      if (cm_LeftPlayerId != ai_Chars[ai_PlayerId].netId)
        sv_MessageBox((intptr_t)"$3AEin Spieler hat die Partie verlassen. Das "
                                "Spiel wurde beendet...$2A%ia[Okay]",
                      0);
    } else
      sv_MessageBox((intptr_t)"$3AEs trat ein Netzwerkfehler auf! Das Spiel "
                              "wurde beendet...$2A%ia[Okay]",
                    0);
  }
  if ((ai_GameFlags & GAME_TUTORIAL) != 0)
    ai_TutorialStop();
  main_EndGame();
}
/* 0x53c9b0, plays the logo movies jowood / 4head / intro / intro_addon (main_MoviePath + "*.mpg", in the window 10,10,0xdc,0xdc) */

void main_PlayIntroMovies(void) {
  char buf[0x104];

  Sleep(400);
  mov_Init();
  sprintf(buf, "%sjowood.mpg", main_MoviePath);
  main_Movie =
      mov_Open(buf, 0, (HINSTANCE)main_pInstance, 10, 10, 0xdc, 0xdc, 0x8a);
  Sleep(100);
  mov_Play(main_Movie);
  Sleep(400);
  sprintf(buf, "%s4head.mpg", main_MoviePath);
  main_Movie =
      mov_Open(buf, 0, (HINSTANCE)main_pInstance, 10, 10, 0xdc, 0xdc, 0x8a);
  sv_PumpMessages();
  Sleep(100);
  mov_Play(main_Movie);
  Sleep(400);
  sprintf(buf, "%sintro.mpg", main_MoviePath);
  main_Movie =
      mov_Open(buf, 0, (HINSTANCE)main_pInstance, 10, 10, 0xdc, 0xdc, 0x8a);
  Sleep(100);
  mov_Play(main_Movie);
  sprintf(buf, "%sintro_addon.mpg", main_MoviePath);
  main_Movie =
      mov_Open(buf, 0, (HINSTANCE)main_pInstance, 10, 10, 0xdc, 0xdc, 0x8a);
  Sleep(100);
  mov_Play(main_Movie);
  sv_PumpMessages();
}
/* 0x53cb40, the outro: fades the music out and waits for the black fade, switches the ambient sounds off, plays outro.mpg (input released, own window), restores the focus, the input and the music volume (msxVolume / 127) and the ambient flag */
void main_PlayOutro(void) {
  int sv;
  D2FADE *f;
  char buf[0x104];

  if (main_MoviesOpen == 0)
    mov_Init();
  snd_FadeMusic(0.0f, 1000);
  f = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 1);
  while ((f->flags & 4) == 0 || msx_FadeTo >= 0.0f)
    sv_RunFrame(0, sv_FrameMask);
  sv = snd_AmbientOn;
  snd_AmbientOn = 0;
  sprintf(buf, "%soutro.mpg", main_MoviePath);
  di_Disabled = 1;
  di_PollKeyboard();
  di_Disabled = 0;
  di_AcquireMouse(0);
  di_AcquireKeyboard(0);
  sv_PumpMessages();
  Sleep(500);
  main_Movie = mov_Open(buf, 0, (HINSTANCE)main_pInstance, 0, 0, 0, 0, 0x8a);
  Sleep(200);
  mov_Play(main_Movie);
  d2_ReleaseFade(f);
  sv_PumpMessages();
  SetFocus(main_Window);
  di_AcquireMouse(1);
  di_AcquireKeyboard(1);
  di_Disabled = 1;
  di_PollKeyboard();
  di_Disabled = 0;
  dii_Last = 0;
  snd_FadeMusic((float)ai_SoundOptions.msxVolume * 0.007874016f, 1000);
  snd_AmbientOn = (unsigned char)sv;
  if (main_MoviesOpen == 0)
    mov_Exit();
}
static char main_DirectLoad[MAX_PATH]; /* the port's DIRECTLOAD=: the save's path, empty without it */
#define MAIN_REPLAY_SAVE "(replay)" /* main_DirectLoad of a single player replay: the recording holds the save */

#define MAIN_SAVE_TAG_LEN 0x10
static char main_NetSaveTag[MAIN_SAVE_TAG_LEN]; /* the port's: SAVETAG=<tag> (main_NetSavePath) */

void main_NetSavePath(char *path, const char *name, const char *ext) {
  if (main_NetSaveTag[0] != 0)
    sprintf(path, "Gamedata\\network\\%s-%s.%s", name, main_NetSaveTag, ext);
  else
    sprintf(path, "Gamedata\\network\\%s.%s", name, ext);
}

/* the port's: the value of the argument name (IP=, PORT=) written without quotes, up to the next space, into out (at
   most size - 1 characters); 1 when cmd has it. A launcher that escapes quotes (zig build run turns IP="x" into
   IP=\"x\") can pass it this way. The name must start the command line or follow a space. */
static int main_UnquotedArg(const char *cmd, const char *name, char *out, int size) {
  const char *r = cmd;
  int n = (int)strlen(name), k = 0;

  while ((r = strstr(r, name)) != 0) {
    if ((r == cmd || r[-1] == ' ') && r[n] != '"' && r[n] != '\\' && r[n] != ' ' && r[n] != 0)
      break;
    r += n;
  }
  if (r == 0)
    return 0;
  for (r += n; *r != 0 && *r != ' ' && k < size - 1; r++)
    out[k++] = *r;
  out[k] = 0;
  return 1;
}
/* the port's: main_OwnDir set up where the exe is in the install. Its options are its own game.INI, a copy of the
   install's on the first start, so the original's options and its keys stay as they are */
static void main_SetupOwnDir(void) {
  char path[MAX_PATH];

  snprintf(path, sizeof(path), "%s\\GildeGold.exe", main_AppDir);
  if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
    return;
  snprintf(main_OwnDir, sizeof(main_OwnDir), "%s\\reguildx\\", main_AppDir);
  CreateDirectoryA(main_OwnDir, 0);
  snprintf(ai_OptionsFileArray, sizeof(ai_OptionsFileArray), "%sgame.INI", main_OwnDir);
}

/* the port's: the own Resources folder as the vfs root, the install's GfxPath below it (main_OwnDir) */
static void main_SetupOwnResources(void) {
  char path[MAX_PATH];

  strcpy(main_BaseGfxPath, (char *)main_GfxPath);
  snprintf((char *)main_GfxPath, sizeof(main_BaseGfxPath) /* main_GfxPath's too */, "%sResources\\", main_OwnDir);
  CreateDirectoryA((char *)main_GfxPath, 0);
  /* main_Init's screenshot folder is made below it */
  snprintf(path, sizeof(path), "%sgamedata", (char *)main_GfxPath);
  CreateDirectoryA(path, 0);
}

void main_GfxFile(char *out, const char *rel) {
  if (vfs_GetPath((char *)rel, vfs_Root, 0, out) == 0)
    sprintf(out, "%s%s", (char *)main_GfxPath, rel);
}

/* 0x53ccf0, the program entry (WinMain: instance, previous, command line, show): reads game.INI (Network / Gfx / Sound / General), parses the command line (STADT=" BERUF=" IP=" PORT=" MO_MONEY FULLSCREEN DIRECTWINDOW), starts the engine
   (main_CreateWindow / main_Init / main_OpenScreen / main_OpenEngine), then runs the main menu or the direct start (a fixed player profile with the BERUF=" job) and the game loop until the program quits */

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE prev, char *cmd, int show) {
  int mode;
  char c;
  int net = 0;
  int autoHost = 0; /* the port's HOST=<players> */
  int autoHostLoad = 0; /* the port's HOSTLOAD=<save> */
  int i, k;
  char *p;
  char *e;
  char *d;
  char *r;
  char *s;
  void *mutex;
  JOBTALENTS job;
  char num[0x80];
  OSVERSIONINFOA vi;
  char bm[0x100];

  main_pInstance = hInst;
  vi.dwOSVersionInfoSize = 0x94;
  GetVersionExA(&vi);
  main_PlatformNT_dx7 = (vi.dwPlatformId != 1);
  GetModuleFileNameA((HMODULE)main_pInstance, ai_OptionsFileArray, 0x104);
  i = 0;
  do {
    c = ai_OptionsFileArray[i];
    main_AppDir[i] = c;
    i++;
  } while (c != 0);
  p = strrchr(main_AppDir, '\\');
  *p = 0;
  p = strrchr(ai_OptionsFileArray, '\\');
  strcpy(p + 1, "game.INI");
  main_SetupOwnDir();
  p = strrchr(ai_OptionsFileArray, '\\');
  /* the port's INI=<file>: the options are that file next to the exe (in main_OwnDir) instead of game.INI, so that
     copies on one PC do not write one file at the same time (tools/netsim.zig gives each its own); the command line
     is upper-cased here already for it */
  strupr(cmd);
  if (main_UnquotedArg(cmd, "INI=", num, sizeof(num)) && strpbrk(num, "\\/:") == 0)
    strcpy(p + 1, num);
  if (main_OwnDir[0] != 0) {
    snprintf(bm, sizeof(bm), "%s\\game.INI", main_AppDir);
    CopyFileA(bm, ai_OptionsFileArray, TRUE);
  }
  he_LoadMessageFilter(ai_OptionsFileArray);
  /* the original read game.ini's [Network] Server here, its server.dll, into ai_aDataPathname + 0x100 and its folder
     into ls_stPathSave.netDir; the port's server is linked in (srv.h) */
  main_TextureDivider =
      GetPrivateProfileIntA("Gfx", "TextureDivider", 0, ai_OptionsFileArray);
  d3_Interpolate = GetPrivateProfileIntA("Gfx", "Interpolate", 1, ai_OptionsFileArray) != 0; /* the port's */
  snd_MusicEnabled = GetPrivateProfileIntA("Sound", "msx", 0, ai_OptionsFileArray);
  main_AmbientSoundOn =
      GetPrivateProfileIntA("Sound", "ambient", 0, ai_OptionsFileArray);
  snd_SfxEnabled = GetPrivateProfileIntA("Sound", "sfx", 0, ai_OptionsFileArray);
  main_WeatherSound =
      GetPrivateProfileIntA("Sound", "weather", 1, ai_OptionsFileArray);
  GetPrivateProfileStringA("General", "Bildmodus", "FULLSCREEN", bm, 0x100,
                           ai_OptionsFileArray);
  strupr(bm);
  if (strcmp(bm, "DIRECTWINDOW") == 0)
    mode = 1;
  else
    mode = MAIN_MODE_FULLSCREEN;
  if (strstr(cmd, "DIRECTWINDOW") != 0)
    mode = 1;
  if (strstr(cmd, "FULLSCREEN") != 0)
    mode = MAIN_MODE_FULLSCREEN;
  GetPrivateProfileStringA("General", "GfxPath", "\\project\\gfx\\",
                           main_GfxPath, 0x104, ai_OptionsFileArray);
  GetPrivateProfileStringA("General", "GamePath", "\\project\\game\\",
                           main_GamePath, 0x104, ai_OptionsFileArray);
  GetPrivateProfileStringA("General", "MoviePath", "\\project\\movie\\",
                           main_MoviePath, 0x104, ai_OptionsFileArray);
  if (main_OwnDir[0] != 0)
    main_SetupOwnResources();
  GetPrivateProfileStringA("General", "Language", "german", txt_Language, 0x40,
                           ai_OptionsFileArray);
  ls_LanguageOf(txt_Language);
  main_ShowIntro =
      GetPrivateProfileIntA("General", "show_intro", 0, ai_OptionsFileArray);
  main_MoviesOpen = main_ShowIntro; /* the intro leaves the player set up */
  ai_GfxResolution = GetPrivateProfileIntA("Gfx", "cur_res", 0, ai_OptionsFileArray);
  ai_ScreenModeW = ai_ScreenModes[ai_GfxResolution].w;
  ai_ScreenModeH = ai_ScreenModes[ai_GfxResolution].h;
  if (strstr(cmd, "MO_MONEY") != 0)
    main_MoneyCheat = 1;
  GetPrivateProfileStringA("General", "Stadt", "Augsburg", ai_CityName, 0x40,
                           ai_OptionsFileArray);
  GetPrivateProfileStringA("Network", "Host", "128.0.0.1", main_NetHost, 0x80,
                           ai_OptionsFileArray);
  ls_stPathSave.port =
      GetPrivateProfileIntA("Network", "Port", NET_DEFAULT_PORT, ai_OptionsFileArray);
  r = strstr(cmd, "STADT=\"");
  if (r != 0) {
    d = ai_CityName;
    s = r + 7;
    e = strchr(s, '"');
    if (e != 0)
      while (s < e)
        *d++ = *s++;
    *d = 0;
  }
  r = strstr(cmd, "BERUF=\"");
  if (r != 0) {
    d = main_JobName;
    s = r + 7;
    e = strchr(s, '"');
    if (e != 0)
      while (s < e)
        *d++ = *s++;
    *d = 0;
  }
  r = strstr(cmd, "IP=\"");
  if (r != 0) {
    d = main_NetHost;
    s = r + 4;
    e = strchr(s, '"');
    if (e != 0)
      while (s < e)
        *d++ = *s++;
    *d = 0;
    net = 1;
  } else if (main_UnquotedArg(cmd, "IP=", main_NetHost, 0x80)) /* the port's: IP=host, see main_UnquotedArg */
    net = 1;
  r = strstr(cmd, "PORT=\"");
  if (r != 0) {
    s = r + 6;
    d = num;
    e = strchr(s, '"');
    if (e != 0 && s < e) {
      k = e - s;
      memcpy(d, s, k);
      d += k;
    }
    *d = 0;
    ls_stPathSave.port = atoi(num);
  } else if (main_UnquotedArg(cmd, "PORT=", num, sizeof(num)))
    ls_stPathSave.port = atoi(num);
  /* the port's HOST=<players>: hosts a new network game for that many players in the city of game.INI / STADT=,
     without the menu (main_SetupHostGame); AUTOPLAY: no clicks needed (main.h).
     Together with IP= on the other machines (tools/netsim.zig starts such a game on one PC) */
  /* the port's HOSTLOAD=<save>: hosts the saved network game Gamedata\network\<save>.SAV without the menu
     (main_SetupHostSaved, as the menu's main_JoinNetworkGame); IP= on the other machines joins it with their own
     saves (main_FindDirectGame). SAVETAG=<tag>: this copy's network saves are <save>-<tag> (main_NetSavePath) */
  if (main_UnquotedArg(cmd, "HOSTLOAD=", main_NetSaveName_str, sizeof(ls_stPathSave.net.save))) {
    autoHostLoad = 1;
    net = 1;
  }
  main_UnquotedArg(cmd, "SAVETAG=", main_NetSaveTag, sizeof(main_NetSaveTag));
  if (main_UnquotedArg(cmd, "HOST=", num, sizeof(num))) {
    autoHost = atoi(num);
    if (autoHost < MAIN_NET_PLAYERS_MIN)
      autoHost = MAIN_NET_PLAYERS_MIN;
    if (autoHost > MAIN_NET_PLAYERS_MAX)
      autoHost = MAIN_NET_PLAYERS_MAX;
    net = 1;
  }
  if (strstr(cmd, "AUTOPLAY") != 0)
    main_AutoPlay = 1;
  /* the port's MINIMIZED: the window starts minimised and does not take the focus (main_CreateWindow), so that the
     copies tools/netsim.zig and tools/netreplay.zig start do not cover the user's windows */
  if (strstr(cmd, "MINIMIZED") != 0)
    main_Minimized = 1;
  /* the port's SEED=<n>: the host's seed of the game (the missions' and the simulation's generator, simrng.zig)
     instead of the clock's, for reproducible runs */
  if (main_UnquotedArg(cmd, "SEED=", num, sizeof(num))) {
    main_Seed = (unsigned int)strtoul(num, 0, 0);
    main_SeedSet = 1;
  }
  /* the port's TIMESCALE=<n>: the time base runs n times faster, and so does a hosted game's server clock
     (src/zig/server/shell.zig): a network test in less time (tools/netsim.zig --timescale; best with NODRAW, netrec.h) */
  if (main_UnquotedArg(cmd, "TIMESCALE=", num, sizeof(num)) && atoi(num) > 1)
    sdl3_TimeScale = atoi(num);
  /* the port's NOSOUND: no sound at all, as with game.INI's [Sound] msx, sfx and weather 0 (no audio device opened):
     network tests that do not depend on the PC's audio (tools/netsim.zig, tools/netreplay.zig) */
  if (strstr(cmd, "NOSOUND") != 0) {
    snd_MusicEnabled = 0;
    snd_SfxEnabled = 0;
    main_WeatherSound = 0;
  }
  /* the port's NETRECORD / REPLAY= (netrec.h): a replay starts as the recorded copy did, without the network */
  netrec_Configure(cmd);
  if (netrec_Replaying() && !netrec_ReplaySolo()) {
    net = 1;
    autoHost = netrec_ReplayHost();
  }
  main_NetStart = net;
  netsum_Configure(cmd); /* the port's: NETSUM / NETSUMDETAIL / NETSUM="prefix" (netsum.h) */
  /* the port's test hooks: TESTPLAYER=<file>, the scripted test player (testplay.h; its setups' TESTSETUP is the
     host's word, which the session reads and hands to every machine: tp_SetupsOn); DIRECTSTART, the direct single
     player start (main_DirectStart, which nothing set), for a test of a single player game without the menus */
  if (main_UnquotedArg(cmd, "TESTPLAYER=", num, sizeof(num)))
    tp_Configure(num);
  if (strstr(cmd, "DIRECTSTART") != 0 && net == 0)
    main_DirectStart = 1;
  /* the port's DIRECTLOAD=<name>: as DIRECTSTART, the single player save Gamedata\Saves\<name>.SAV loaded as the
     load window loads it (a test of a load without the menus) */
  if (main_UnquotedArg(cmd, "DIRECTLOAD=", num, sizeof(num)) && net == 0) {
    snprintf(main_DirectLoad, sizeof(main_DirectLoad), "Gamedata\\Saves\\%s.SAV", num);
    main_DirectStart = 1;
  }
  /* a single player game's replay starts as the direct start, a loaded one with the recorded save (netrec_Save),
     however its recording started */
  if (netrec_ReplaySolo()) {
    unsigned int len;

    main_DirectStart = 1;
    if (netrec_Save(&len) != 0)
      strcpy(main_DirectLoad, MAIN_REPLAY_SAVE);
    else
      main_DirectLoad[0] = 0;
  }
  /* the port's MULTI: no single instance check, so that a host and its clients can run on one PC (network tests) */
  if (strstr(cmd, "MULTI") == 0 && main_CreateMutex(&mutex) != 0)
    exit(1);
  if (main_CreateWindow(hInst, show, mode) == 0) {
    main_Exit();
    return 0;
  }
  netsum_Trace("main: window created");
  if (main_Init() == 0) {
    main_Exit();
    return 0;
  }
  netsum_Trace("main: init done");
  /* the intro after main_OpenScreen, the port's (the original plays it before): the movies are shown through the
     Direct3D device (dd_PresentImage), which main_OpenScreen creates */
  if (main_OpenScreen(mode) == 0) {
    main_Exit();
    return 0;
  }
  netsum_Trace("main: screen open");
  if (main_ShowIntro != 0)
    main_PlayIntroMovies();
  if (main_OpenEngine() == 0) {
    main_Exit();
    return 0;
  }
  netsum_Trace("main: engine open");
  do {
    if (main_DirectStart == 0 && net == 0) {
      main_Menue();
      if (main_ScreenRestart != 0) {
        main_ShutdownScreen();
        sv_PumpMessages();
        if (main_OpenScreen(mode) == 0) {
          main_Exit();
          return 0;
        }
        main_ScreenRestart = 0;
        sv_PumpMessages();
      }
    } else if (main_DirectLoad[0] != 0) {
      strcpy(main_NetSaveName_str, main_DirectLoad);
      ai_GameFlags = (GAME_LOADED | GAME_SINGLE);
    } else if (main_DirectStart != 0) {
      k = 0x38;
      if (main_JobName[0] != 0) {
        for (i = 0; i < 0x5f; i++) {
          if (strcmpi(main_JobName, txt_Ptrs[TXT_BERUFE_MAENNLICH + i]) == 0) {
            k = i;
            break;
          }
        }
      }
      ai_GameFlags = (GAME_NEW | GAME_SINGLE);
      init_PlayerProfileData.tool1 = (unsigned char)util_Random(0x5f) + 1;
      init_PlayerProfileData.tool2 = (unsigned char)util_Random(0x5f) + 1;
      init_PlayerProfileData.job = (unsigned char)k;
      init_PlayerProfileData.status = 0x12;
      init_PlayerProfileData.coat = AI_CREST_PICTURE;
      init_PlayerProfileData.sex = 0;
      init_PlayerProfileData.faith = 1;
      init_PlayerProfileData.modelId = gm_HeadIconNumber("patrizier_MANN2") + 0x639;
      strcpy(init_PlayerProfileData.firstName, "Tobias");
      strcpy(init_PlayerProfileData.familyName, "Severin");
      job = gm_GetJobTalents(init_PlayerProfileData.job);
      memcpy(init_PlayerProfileData.talents, job.skills, 5);
      init_PlayerProfileData.talents[3] = 0xa8;
      init_PlayerProfileData.talents[0] = 0;
      init_PlayerProfileData.talents[1] = 0;
      hst_SetTextsOn(1);
    } else if (autoHostLoad) {
      ai_GameFlags = GAME_NETWORK;
      if (!main_SetupHostSaved()) {
        netsum_Trace("main: HOSTLOAD: no network save %s", main_NetSaveName_str);
        ai_GameFlags = 0;
      }
    } else {
      ai_GameFlags = (GAME_NEW | GAME_NETWORK);
      if (autoHost != 0) {
        ai_NumPlayers = autoHost;
        main_SetupHostGame();
      }
    }
    if (netrec_ReplaySolo())
      ai_GameFlags = (int)netrec_ReplayFlags();
    ai_LeaveGame = 1;
    netsum_Trace("main: game flags 0x%x", ai_GameFlags);
    if (ai_GameFlags != 0 && main_QuitProgram == 0) {
      do {
        main_GameLoop(0);
      } while (ai_LeaveGame != 0);
    }
    if (main_DirectStart != 0 || net != 0)
      main_QuitProgram = 1;
    sv_PopRequest = 0;
    sv_FrameDepth = 0;
  } while (main_QuitProgram == 0);
  main_Exit();
  if (main_ScreenSaverOff != 0)
    main_SetScreenSaver(1);
  return 1;
}

/* ---- full-link gap data (tools/full_addrs.py) ---- */
#define GAPDATA __declspec(align(1)) unsigned char
int main_GfxOn =
    1; /* 0x624560, nonzero when the round change shows its pages and fades (main_EndRound, main_RoundReport and main_BeginPlayerRound test it) */
int init_AiTown =
    1; /* 0x624564: .data initial 1, no writer in the exe; nonzero = the opening also stocks the free buildings of the class-1 table and sends the computer players' mail (the AI part of the town) */
int main_Switch624568 =
    1; /* 0x624568, 1 like the on-switches around it; no reader in the image (a switch whose readers /OPT:REF removed, or read by none) */
int main_AutoSaveOn =
    1; /* 0x62456c, nonzero: the end of a round writes the autosave (main_GameLoop, a single player game not in the menu); never written (reasoned: a switch) */
int cm_RunCharacters =
    1; /* 0x624570, 1: a later server time also updates the characters' needs and runs the masters' evaluations (cm_ExTime); never written (reasoned: a switch) */
int cm_RunRating =
    1; /* 0x624574, 1: a later server time also advances the rating base and recounts the characters every 6 minutes */
int cm_RunEvents =
    1; /* 0x624578, 1: a later server time also runs the event handlers */
int main_ObjectsOn =
    1; /* 0x62457c, nonzero: sv_RunFrame draws the gui objects (d2_DrawObjects) each frame */
signed char ai_MissionMode =
    -2; /* 0x624580, the mission kind chosen (5: one mission only, -1: none) */
int main_AmbientSoundOn =
    1; /* 0x624584, the [Sound] ambient key of game.INI (WinMain stores it; no reader in the image) */
unsigned char main_GfxPath[264] = {
    0x5c, 0x70, 0x72, 0x6f, 0x6a, 0x65, 0x63, 0x74, 0x5c, 0x67,
    0x66, 0x78, 0x5c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00}; /* 0x624588, the GfxPath option (the vfs root and the base of the screenshot folder) */
char main_GamePath[264] = {
    0x5c, 0x70, 0x72, 0x6f, 0x6a, 0x65, 0x63, 0x74, 0x5c, 0x67,
    0x61, 0x6d, 0x65, 0x5c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00}; /* 0x624690 */
char main_MoviePath[0x104] = {
    0x5c, 0x70, 0x72, 0x6f, 0x6a, 0x65, 0x63, 0x74, 0x5c, 0x6d, 0x6f, 0x76,
    0x69, 0x65, 0x5c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}; /* 0x624798 */
unsigned char ai_NumPlayers = 1;                     /* 0x62489c */
int ai_MissionPartner = -1; /* 0x6248a0, the mission partner (-1 none) */
RECT sv_ViewRect = {
    0, 0, 694,
    600}; /* 0x6248a4, the game view rectangle (sv.h names its fields sv_ViewRectLeft .. sv_ViewRectBottom) */
int main_ClockScale =
    100; /* 0x6248b4, a clock update's game seconds: (speed * 0.00625 + 0.5) * this (sv_ClockSeconds) */
char main_CitiesDir[128] =
    "gamedata/cities"; /* 0x6248b8, the folder of the city files (.CTY / .NET / .INI / standard.scr): the original passes this buffer, not a literal (init_StartNetworkGame, init_LoadCityINI, main_StartCityGame, main_HostNetworkGame, main_Menue, main_ChooseCity, main_GameLoop) */
int main_MessageBox =
    -1; /* 0x624938, the message box open over the character creation (sv_OpenMessageBox), -1 = none */
int ai_GameFlags = 0;  /* 0x6f23f8 */
int ai_Difficulty = 0; /* 0x6f23fc */
struct SBBANK *snd_SystemBank =
    0; /* 0x6f2400, the handle of the system sample bank system.sbf (main_ 0x532160 loads it) */
struct SBBANK *snd_Bank = 0;          /* 0x6f2404, the sample bank */
struct SBBANK *snd_ThunderBank = 0;   /* 0x6f2408 */
struct SBBANK *snd_BookBank = 0;      /* 0x6f240c */
struct SBBANK *snd_RoomBank = 0;      /* 0x6f2410 */
struct SBBANK *snd_TransportBank = 0; /* 0x6f2414 */
struct MSXTRACK *main_MenuSong =
    0; /* 0x6f2418, the main menu's song (main_Menue) */
int main_Movie =
    0; /* 0x6f241c, the id mov_Open gave the movie that plays (intro movies, outro.mpg) */
GAPDATA full_data_6f2420[8] = {0}; /* 0x6f2420 */
int main_StartCoupleOn =
    0; /* 0x6f2428, nonzero: main_GameLoop creates the starting couple (main_CreateStartCouple) after main_StartGame in a single player game; no writer in the image */
int main_TextureDivider =
    0; /* 0x6f242c, the Gfx/TextureDivider key of game.INI */
int main_StartHouseCheat =
    0; /* 0x6f2430, no writer in the exe: nonzero gives the first kind 6 character its start house ( */
int main_NetStart = 0; /* the port's: HOST= or IP= on the command line (main.h) */
int main_AutoPlay = 0; /* the port's: AUTOPLAY on the command line (main.h) */
int main_Minimized = 0; /* the port's: MINIMIZED on the command line (main.h) */
int main_SeedSet = 0;       /* the port's: SEED=<n> on the command line (main.h) */
unsigned int main_Seed = 0; /* the port's: its value */
int main_DirectStart =
    0; /* 0x6f2434, nonzero: WinMain skips the main menu, starts the single player game at once (main_JobName picks the job) and quits after it; no writer in the image */
int cm_TutorialActive = 0; /* 0x6f2438 */
int main_UnreadBss =
    0; /* 0x6f243c, no surviving instruction or pointer refers to it: data of functions /OPT:REF removed; size from the neighbours' addresses */
int init_BonusStart =
    0; /* 0x6f2440, a start bonus switch (a guess: only read, 0 in .data; init_CreateOpponents, main_GameLoop) */
int main_MoneyCheat =
    0; /* 0x6f2444, set from the command line switch "MO_MONEY" (main.c); nonzero gives 500000 start money instead of 2000 and the first kind 6 character its starter buildings */
int gm_AllowAll = 0;        /* 0x6f2448 */
int cm_FightFixedLight = 0; /* 0x6f244c */
int ai_DebugHotkeys =
    0; /* 0x6f2450, a debug switch (no writer in the exe): lc.c's study / tavern keys */
GAPDATA full_data_6f2454[8] = {0}; /* 0x6f2454 */
int main_DevMenu =
    0; /* 0x6f245c, nonzero: the main menu shows the data-tool buttons */
int main_TextReopen = 0;     /* 0x6f2460 */
int ai_WriteActionTable = 0; /* 0x6f2464, set: write the action table */
int main_HmtMode = 0;        /* 0x6f2468 */
int main_HmtBuild = 0;       /* 0x6f246c */
char main_JobName[0x104] = {
    0}; /* 0x6f2470, the job name of the BERUF=" command line option (WinMain: the starting job, matched against TXT_BERUFE_MAENNLICH, else 0x38) */
int main_MoviesOpen =
    0; /* 0x6f2574, nonzero while the movie player is set up (mov_Init); the outro opens and closes it itself otherwise */
int main_ShowIntro =
    0; /* the "show_intro" key of game.INI [General]: WinMain plays the intro movies; set by the game options screen */
int snd_MusicEnabled =
    0; /* 0x6f2578, the "msx" setting of game.INI [Sound]: music enabled */
int snd_SfxEnabled =
    0; /* 0x6f257c, the "sfx" setting of game.INI [Sound]: effects and voices on */
int main_WeatherSound =
    0; /* 0x6f2580, the "weather" key of [Sound] (WinMain): the rain / weather sounds play */
int main_Inactive =
    0; /* 0x6f2584, 1 while the app is deactivated (main_ActivateApp) */
HWND main_Window = 0;     /* 0x6f2588, the game window ("Die Gilde") */
char main_ScreenOpen = 0; /* 0x6f258c, the video mode is open ( */
int ai_CurrentPlayer =
    0; /* 0x6f2590, the player index whose turn the local round loop simulates */
int cm_NetFlags = 0; /* 0x6f2594, flags */
int main_Round = 0;  /* 0x6f2598, the round number (1 at the game start) */
int ai_GameOver = 0; /* 0x6f259c */
int ai_LeaveGame =
    0; /* 0x6f25a0, set with ai_GameOver when the menu leaves the game (the
                       load window / the game loop end); main.c clears it when a game
                       starts ( */
int main_ScreenRestart =
    0; /* 0x6f25a4, nonzero: the screen must be re-initialised (set by the gfx options screen 0x5d5fd0 when the resolution changed) */
int main_DayEnding =
    0; /* 0x6f25a8, set by sv_RunFrame when the day ends (hour 23 or the end request) before it pops to main_GameLoop, cleared by main_GameLoop before the next day */
unsigned char ai_GameState = 0; /* 0x6f25ac */
/* the two flags after ai_GameState are objects of their own (the original reads each as a byte: no views of it) */
unsigned char main_GameEnded =
    0; /* 0x6f25ad, nonzero when the player has reached the game's goal: the round start plays the fanfare and the outro (cleared at the game start) */
unsigned char sv_MenuOpen = 0; /* 0x6f25ae, 1 while a menu screen runs */
int main_ReplaceFigureOn =
    0; /* 0x6f25b0, nonzero: a bankrupt player's figure is replaced (main_RoundReport calls main_ReplaceFigure then clears it); no writer in the image */
int main_QuitProgram =
    0; /* 0x6f25b4, set by quit / Escape / WM_QUIT: WinMain exits */
unsigned short ai_PlayerId =
    0; /* 0x6f25b8: the local player's character id (the owner field of the building records); main.c's by place (main's .bss block 0x6f23f8 .. 0x6f2640) */
int main_ScreenSaverOff =
    0; /* 0x6f25bc, the screen saver was switched off and is restored at exit */
int main_NoRoundFade =
    0; /* 0x6f25c0, 1 skips the black fade before the round page (set by main_RoundReport, cleared at the game start) */
int main_UdpOpen =
    0; /* 0x6f25c4, the udp socket of the network game is open (udp_Init .. udp_Exit) */
int cm_RequestedSaveSlot = 0; /* 0x6f25c8 */
char cm_RequestedSaveName[0x40] = {
    0}; /* 0x6f25d0, the save name a save request carried (cm.c copies it, sv_RunFrame saves) */
int main_LastLoadProgress =
    0; /* 0x6f2610, the last loading progress the load callback drew */
struct D3BGF *main_BookObject =
    0; /* 0x6f2614, the book object "Buch" loaded at the game start (d3io_LoadObjectRef; released at the end) */
int ai_EventId = 0; /* 0x6f2618 */
int he_EventTop =
    0; /* 0x6f261c, the highest used index of he_Evts (own object: ai_EventId is a 4-byte int) */
int he_QuickTop = 0;               /* 0x6f2620 / */
char he_FindFirst = 0;             /* 0x6f2624, he.h */
GAPDATA full_data_6f2625[3] = {0}; /* 0x6f2625 */
int he_FindUnused = 0;             /* 0x6f2628, he.h */
HEEVSLOT *he_ActiveSlot =
    0; /* 0x6f262c, he.h; owner he or main (an open question of he.c) */
unsigned char he_SlotConfirmed = 0; /* 0x6f2630, he.h */
GAPDATA full_data_6f2631[3] = {0};  /* 0x6f2631 */
int he_ReaperMusic =
    0; /* 0x6f2634, he.h; owner he or main (an open question of he.c) */
AIBLD *he_PatrolBuilding =
    0; /* 0x6f2638, he.h; owner he or main (an open question of he.c) */
int he_MessageFilterMask =
    0; /* 0x6f263c, he.h; owner he or main (an open question of he.c) */
char he_OptsPathArr
    [256]; /* 0x6fa0e0, the options INI path he_LoadMessageFilter copies from ai_OptionsFileArray for its
                      GetPrivateProfileIntA / WritePrivateProfileStringA calls (he_SaveMessageFilter) */
int he_TipOrder_gzu2
    [0x20]; /* 0x6fa1e0, he.h: the tip order (the 27 tip text slots, gm_Shuffled fills it) */
HEHINT he_Hints_arr
    [128]; /* 0x6fa260, he.h: the tutorial hint table (he_OpenHelpEvents fills it, he_RunHint walks it) */
int he_BarView_val;             /* 0x6faa60, he.h */
HEEVSLOT he_EventSlots_tbl[16]; /* 0x6faa80, he.h: the event bar's 16 slots */
AIJOB he_Evts[0x400];     /* 0x6fab40, the event / job records */
AIJOB *he_QuickList
    [0x100]; /* 0x74db40, the event records shown in the event bar (he_QuickTop the last used) */
HEHANDLER he_AllocHandlersTbl
    [0xa8]; /* 0x74df40, he.h: the event alloc handlers by type (he_SetEventHandlers) */
GMCARRYREC
gm_CarryRecords[0x100]; /* 0x74e1e0, f3gm_carry.h: the carried-goods records */
struct AIJOB *
    main_CursorPtr; /* 0x7585e0, he.h: the record he_NextEvent stands on, 0: the search ended */
int he_EventCnt; /* 0x7585e4 */
HEHANDLER he_aRunHandlers
    [0xa8]; /* 0x758600, the event run handlers by type (he_SetEventHandlers) */
HEGFXINFO
he_GraphicsInfos_arr[0x40]; /* 0x7588a0, he.h: the gfx infos (he_CreateGfxInfo) */
HEAPEVENT
he_ApEvents[0x100]; /* 0x758ca0, he.h: the AP events (he_AddApEvent) */
struct SBBANK *main_SoundBanksArray
    [0x80]; /* 0x75df20, the loaded sample-bank handles (main_PreloadSound fills, main_FreeSoundBanks frees; the next object is ai_nSeedMission 0x75e120) */
void *main_pInstance; /* 0x75e140, its instance handle (HINSTANCE) */
MAINFAMILY
main_Family_gw7; /* 0x75e180, the character creation's family and talents */
char main_NetHost
    [0x80]; /* 0x75e1c0, the network host address ([Network] Host of game.INI, read with size 0x80 at 0x53ccf0; up to main_AppDir 0x75e240) */
char main_AppDir[288]; /* 0x75e240 */
/* the port's own folder, reguildx\ next to the exe (with its '\'), where reguildx.exe runs from the install (next to
   GildeGold.exe): its options, its Resources (the vfs root, with the install's below it) and its logs, so that
   nothing of the original's is written; empty elsewhere (the staged run directory, tools/stage.zig) */
char main_OwnDir[MAX_PATH];
char main_BaseGfxPath[264];
char main_NetSaveName_str
    [MAX_PATH]; /* 0x75e360, the network game's city / save name (sprintf "%s/%s.net", read for "gamedata/network/%s.SAV"); size: 257..288 bytes, as LINK's pad puts ai_OptionsFileArray (32-aligned) at 0x75e480 and no code reads past the name (tools/exe/commongaps.py); MAX_PATH taken */
int main_PlatformNT_dx7; /* 0x75e62c, the OS is NT based (dwPlatformId != VER_PLATFORM_WIN32_WINDOWS) */
struct SBBANK *
    main_BankWind; /* 0x75e630, the wind sample bank (sb_LoadSampleBank "natur\wind.sbf" at the game start) */
unsigned int
    ai_nSeedMission; /* 0x75e120, the random seed of the missions (as mission.h) */
int ai_Rivals[7]; /* 0x75e160 .. */
char ai_OptionsFileArray
    [288]; /* 0x75e480, the INI the options are read from and written to */
int init_StatusForm; /* 0x75df00, the panel form the load status is printed in */
INIT_PLAYER init_PlayerProfileData; /* 0x75e5a0 */
char ai_aDataPathname[608];          /* 0x75dca0, the data path */
LSSAVE ls_stPathSave;             /* 0x75e640 */

/* unlinked: an empty function; LINK folds it (/OPT:ICF) into d3io_NoopCallback, 0x44ee40, where the original's
   calls of it in main_RunTitle .. main_GameLoop (no push) point; the loading form registers it with tb_OpenFunction */
void main_Nothing(void) {}
