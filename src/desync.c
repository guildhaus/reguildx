/* The port's desync record and notice: include/desync.h. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "ai_types.h"
#include "d2_types.h"
#include "d2.h"
#include "io_text.h"
#include "sv.h"
#include "f3gm.h" /* ai_GameFlags */
#include "ai.h"
#include "ver.h"
#include "netsum.h"
#include "netsumfmt.h"
#include "desync.h"
#include "main.h"

extern char ai_OptionsFileArray[288]; /* main.c: the options file (game.INI or INI=) */
extern unsigned short ai_PlayerId;

/* a game that flips apart and together again many times writes this many records, not more */
#define DS_RECORDS_MAX 3

static int ds_Records;
static char ds_Folder[96]; /* the last record's folder, below the own folder, as the box names it */
static int ds_Year, ds_Hour, ds_Min;
static int ds_BoxPending;
static int ds_Form = -1, ds_FirstWin, ds_TextWin;

static void ds_Info(const char *path, int minutes, int ticks, const SYSTEMTIME *t) {
  unsigned long long build, data;
  FILE *f = fopen(path, "w");

  if (f == 0)
    return;
  ver_Get(&build, &data);
  fprintf(f, "reguildx desync record\n");
  fprintf(f, "first differing minute: year %d %02d:%02d\n", ds_Year, ds_Hour, ds_Min);
  fprintf(f, "player: %d of %d, character %d (netId %d)\n", ai_NetPlayer, ai_NumPlayers, ai_PlayerId,
          ai_PlayerId < AI_MAX_CHARS ? ai_Chars[ai_PlayerId].netId : -1);
  fprintf(f, "build: %016llx\ngame data: %016llx\n", build, data);
  fprintf(f, "options file: %s\n", ai_OptionsFileArray);
  fprintf(f, "minutes in netsum-p%d.log: %d\n", ai_NetPlayer, minutes);
  fprintf(f, "ticks in netsum-p%d.ticks: %d\n", ai_NetPlayer, ticks);
  fprintf(f, "written: %04d-%02d-%02d %02d:%02d:%02d\n", t->wYear, t->wMonth, t->wDay, t->wHour, t->wMinute,
          t->wSecond);
  fclose(f);
}

/* the record of a desync: desync.h names the files */
static void ds_Write(void) {
  SYSTEMTIME t;
  char dir[MAX_PATH], path[MAX_PATH + 32];
  int minutes, ticks;

  GetLocalTime(&t);
  main_OwnFile(dir, sizeof(dir), "desync");
  CreateDirectoryA(dir, 0);
  sprintf(ds_Folder, "desync\\%04d-%02d-%02d_%02d-%02d-%02d_p%d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
          t.wSecond, ai_NetPlayer);
  main_OwnFile(dir, sizeof(dir), ds_Folder);
  if (!CreateDirectoryA(dir, 0) && GetLastError() != ERROR_ALREADY_EXISTS) {
    netsum_Trace("desync: no record, the folder %s cannot be made", dir);
    return;
  }
  sprintf(path, "%s\\netsum-p%d.log", dir, ai_NetPlayer);
  {
    char detail[MAX_PATH + 32];

    sprintf(detail, "%s\\netsum-p%d.detail", dir, ai_NetPlayer);
    minutes = ns_RingDump(netsum_Head(), path, detail);
    sprintf(detail, "%s\\netsum-p%d.ticks", dir, ai_NetPlayer);
    ticks = ns_TickDump(detail, netsum_Head(), ds_Year, ds_Hour, ds_Min);
  }
  sprintf(path, "%s\\game.ini", dir);
  CopyFileA(ai_OptionsFileArray, path, FALSE);
  sprintf(path, "%s\\info.txt", dir);
  ds_Info(path, minutes, ticks, &t);
  netsum_Trace("desync: record written to %s, year %d %02d:%02d, %d minutes, %d ticks", dir, ds_Year, ds_Hour,
               ds_Min, minutes, ticks);
  /* last, so that the tail has the line above */
  sprintf(path, "%s\\nettrace-p%d.log", dir, ai_NetPlayer);
  netsum_TraceTail(path);
}

void desync_Arrived(int apart, int year, int hour, int min) {
  if (!apart || ds_Records >= DS_RECORDS_MAX)
    return;
  ds_Records++;
  ds_Year = year;
  ds_Hour = hour;
  ds_Min = min;
  ds_Write();
  ds_BoxPending = 1;
}

/* the box's view still is the one it opened: a scene's or a screen's end may have closed it, and its index may
   hold another view since */
static int ds_FormOpen(void) {
  const D2VIEW *v = &d2_Views_jzo5[ds_Form];

  return v->active && v->nwins > 0 && v->wins[0] == ds_FirstWin;
}

static void ds_Open(void) {
  char text[640];

  sprintf(text,
          "$3ADie Spiele sind nicht mehr synchron!$2AAb Jahr %d, %02d:%02d Uhr rechnen die Spieler mit "
          "unterschiedlichen St\xe4" "dten. Das Spiel l\xe4uft weiter, aber nicht mehr bei allen gleich.$2A"
          "Jeder Rechner hat seine Daten dazu im Ordner %s%s abgelegt. Bitte packt die desync-Ordner aller "
          "Spieler in ein Zip und schickt es mit einer kurzen Beschreibung an die Entwickler.$2A%%ia[Okay]",
          ds_Year, ds_Hour, ds_Min, main_OwnDir[0] != 0 ? "reguildx\\" : "", ds_Folder);
  ds_Form = d2_OpenForm(0, 0, "misc\\Messagebox_BIG");
  if (ds_Form < 0)
    return;
  ds_FirstWin = d2_Views_jzo5[ds_Form].wins[0];
  d2_CentreViewWindows(ds_Form);
  io_PrintText((intptr_t)text);
  ds_TextWin = d2_LastWindow;
  netsum_Trace("desync: box shown (year %d %02d:%02d, %s)", ds_Year, ds_Hour, ds_Min, ds_Folder);
}

void desync_Frame(unsigned int mask) {
  if (ds_Form >= 0) {
    if (!ds_FormOpen()) {
      netsum_Trace("desync: box closed by the screen");
      ds_Form = -1;
    } else if (d2_ClickId == D2CLICK_TEXT && d2_HitWindow == ds_TextWin) {
      d2_CloseView(ds_Form);
      ds_Form = -1;
      netsum_Trace("desync: box closed by the player");
    }
    return;
  }
  /* over the town, like the options menu: not inside a scene, a dialog or another box */
  if (ds_BoxPending && (ai_GameFlags & GAME_NETWORK) != 0 && (mask & 0x2000) != 0 &&
      sv_FrameDepth == sv_FrameBase && sv_MessageBoxOpen == 0) {
    ds_BoxPending = 0;
    ds_Open();
  }
}
