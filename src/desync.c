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
#include "cm.h"
#include "cm_types.h"
#include "ls.h"
#include "mem.h"
#include "vfs.h"
#include "worldguard.h"

extern char ai_OptionsFileArray[288]; /* main.c: the options file (game.INI or INI=) */
extern unsigned short ai_PlayerId;

/* a game that flips apart and together again many times writes this many records, not more */
#define DS_RECORDS_MAX 3

static int ds_Records;
static char ds_Folder[96]; /* the last record's folder, below the own folder, as the box names it */
static int ds_Year, ds_Hour, ds_Min;
static int ds_BoxPending;
static int ds_Form = -1, ds_FirstWin, ds_TextWin;
static int ds_ResyncButton = -1; /* the host's box's [Abgleichen] */
static int ds_Resynced;          /* the box says the games were resynced */
static int ds_AutoResync;        /* RESYNC on the command line */
static int rs_Closing;           /* CMSYS_RESYNC_CLOSE came: the views close, then the wait (desync_ResyncWait) */
static int rs_Stopped;           /* CMSYS_RESYNC came: the turns stand until the load */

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

static int ds_Host(void) { return (ai_GameFlags & GAME_HOST) != 0; }

static void ds_Open(void) {
  char text[768], record[320];
  int first;

  sprintf(record,
          "Jeder Rechner hat seine Daten dazu im Ordner %s%s abgelegt. Bitte packt die desync-Ordner aller "
          "Spieler in ein Zip und schickt es mit einer kurzen Beschreibung an die Entwickler.$2A",
          main_OwnDir[0] != 0 ? "reguildx\\" : "", ds_Folder);
  if (ds_Resynced)
    sprintf(text, "$3ADie Spiele waren nicht mehr synchron und wurden abgeglichen.$2A%s%%ia[Okay]", record);
  else
    sprintf(text,
            "$3ADie Spiele sind nicht mehr synchron!$2AAb Jahr %d, %02d:%02d Uhr rechnen die Spieler mit "
            "unterschiedlichen St\xe4" "dten. Das Spiel l\xe4uft weiter, aber nicht mehr bei allen gleich. %s$2A"
            "%s%s%%ia[Okay]",
            ds_Year, ds_Hour, ds_Min,
            ds_Host() ? "Mit [Abgleichen] \xfc" "bernehmen alle Spieler deinen Stand."
                      : "Der Spieler, der das Spiel erstellt hat, kann die Spiele abgleichen.",
            record, ds_Host() ? "%ia[Abgleichen]    " : "");
  ds_ResyncButton = -1;
  ds_Form = d2_OpenForm(0, 0, "misc\\Messagebox_BIG");
  if (ds_Form < 0)
    return;
  ds_FirstWin = d2_Views_jzo5[ds_Form].wins[0];
  d2_CentreViewWindows(ds_Form);
  first = io_PrintText((intptr_t)text);
  ds_TextWin = d2_LastWindow;
  if (!ds_Resynced && ds_Host() && first >= 0)
    ds_ResyncButton = d2_GetWinObj(ds_Form, 0, first);
  netsum_Trace("desync: box shown (year %d %02d:%02d, %s%s)", ds_Year, ds_Hour, ds_Min, ds_Folder,
               ds_Resynced ? ", resynced" : "");
}

static void ds_Close(void) {
  if (ds_Form >= 0 && ds_FormOpen())
    d2_CloseView(ds_Form);
  ds_Form = -1;
}

static void ds_RequestResync(const char *how) {
  int rec[CMSYS_ARGS];

  memset(rec, 0, sizeof(rec));
  cm_SendExSysMessage(CMSYS_RESYNC_REQUEST, rec);
  netsum_Trace("resync: asked (%s)", how);
}

void desync_Configure(const char *cmd) {
  const char *p;

  for (p = strstr(cmd, "RESYNC"); p != 0; p = strstr(p + 1, "RESYNC"))
    if ((p == cmd || p[-1] == ' ' || p[-1] == '"') && (p[6] == 0 || p[6] == ' ' || p[6] == '"'))
      ds_AutoResync = 1;
}

void desync_ResyncClose(void) {
  if (rs_Closing)
    return;
  rs_Closing = 1;
  sv_CloseViews();
  netsum_Trace("resync: the views close");
}

void desync_ResyncStop(void) { rs_Stopped = 1; }

int desync_ResyncStands(void) { return rs_Stopped; }

int desync_ResyncDue(void) { return rs_Closing && sv_ViewsClosed(); }

/* the host's state: its snapshot, sent (0 when it cannot be: a fight is built, which no save holds, or no memory),
   or the host's as it arrives */
static unsigned char *rs_State(unsigned int *size) {
  unsigned char *data, *packed;
  unsigned int n = 0;

  *size = 0;
  if (!ds_Host()) {
    while (ai_GameOver == 0 && (cm_LoadBuf == 0 || cm_LoadReceived < cm_dwLoadSize)) {
      sv_PumpMessages();
      sv_PumpNet();
      cm_TakeLoadBlocks();
    }
    *size = cm_dwLoadSize;
    return (unsigned char *)cm_LoadBuf;
  }
  if (cm_FightsRunning())
    return 0;
  data = ls_SnapshotWrite(size);
  packed = data != 0 ? vfs_Gzip(data, *size, &n) : 0;
  if (packed == 0 || !ls_ResyncSend(packed, n)) {
    free(data);
    data = 0;
  } else
    netsum_Trace("resync: the state of %u bytes sent in %u", *size, n);
  free(packed);
  return data;
}

void desync_ResyncWait(void) {
  int rec[CMSYS_ARGS], dlg, ok = 0;
  unsigned char *data;
  unsigned int size;

  memset(rec, 0, sizeof(rec));
  ds_Close();
  ds_BoxPending = 0;
  cm_SendExSysMessage(CMSYS_RESYNC_READY, rec);
  netsum_Trace("resync: the views are closed, ready");
  dlg = sv_OpenMessageBox((intptr_t)"$2A$ZDie Spiele werden abgeglichen...", 0);
  d2_SetViewEnabled(dlg, 0);
  while (ai_GameOver == 0) {
    sv_RunFrame(0, 0x67fff | SV_FRAME_SYNC); /* the game frame's, modal: the town runs on beneath the box */
    if (!rs_Stopped)
      continue;
    if (cm_LoadBuf != 0)
      mem_Free(cm_LoadBuf);
    cm_LoadBuf = 0;
    cm_dwLoadSize = 0;
    cm_LoadReceived = 0;
    data = rs_State(&size);
    if (data == 0 && ds_Host()) {
      rs_Stopped = 0;
      cm_SendExSysMessage(CMSYS_RESYNC_LATER, rec);
      netsum_Trace("resync: no snapshot now (a fight is built), later");
      continue;
    }
    d2_CloseView(dlg);
    dlg = -1;
    worldguard_Open(); /* the load writes the World at the stream's stop, as a message there would */
    ok = data != 0 && ls_ResyncLoad(data, size);
    worldguard_Close();
    if (ds_Host())
      free(data);
    else if (cm_LoadBuf != 0)
      mem_Free(cm_LoadBuf);
    cm_LoadBuf = 0;
    netsum_Trace("resync: year %d %02u:%02d: the host's state of %u bytes %s", ai_Clock.year, ai_Clock.hour,
                 ai_Clock.min, size, ok ? "loaded" : "not loaded");
    rs_Stopped = 0;
    cm_SendExSysMessage(CMSYS_RESYNC_DONE, rec);
    break;
  }
  if (dlg >= 0)
    d2_CloseView(dlg);
  rs_Closing = 0;
  sv_ReleaseViews();
  ds_Resynced = ok;
  ds_BoxPending = ok;
}

void desync_Frame(unsigned int mask) {
  if (ds_Form >= 0) {
    if (!ds_FormOpen()) {
      netsum_Trace("desync: box closed by the screen");
      ds_Form = -1;
    } else if (ds_AutoResync && ds_ResyncButton >= 0) {
      ds_Close();
      ds_RequestResync("RESYNC");
    } else if (d2_ClickId == D2CLICK_TEXT && d2_HitWindow == ds_TextWin) {
      d2_CloseView(ds_Form);
      ds_Form = -1;
      if (ds_ResyncButton >= 0 && d2_PointerObj == ds_ResyncButton)
        ds_RequestResync("the box's button");
      else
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
