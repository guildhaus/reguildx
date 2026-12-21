/* server_main.c -- server.dll: DllMain, Init / Exit, and the server thread that announces the game, accepts
   connections, distributes the save game and relays messages. */
#include <stdio.h>
#include <string.h>
#include <process.h>
#include <winsock2.h>
#include "err.h"
#include "mem.h"
#include "net.h"
#include "cm.h"
#include "vfs.h"
#include "server_main.h"
#include "udp.h" /* udp_Announce */
#include <stdarg.h>

void srv_Main(void *arg);
void srv_Start(void);
unsigned int srv_Open(int port);
void srv_Shutdown(void);
int srv_Accept(void);
int srv_RecvPacket(SRVCLIENT *c);
int srv_SendPacket(SRVCLIENT *c);
int srv_Receive(void);
int srv_Send(void);
int srv_PushRecv(SRVCLIENT *c, G17MSG *src);
void srv_FreeSent(SRVCLIENT *c, G17MSG *m);
int srv_Exec(void);

extern char srv_IniName[0x104];  /* server:0x101db580 */
extern int srv_Port;            /* server:0x11760c68 */
extern int srv_Ready;            /* server:0x11760c70 */
extern unsigned long srv_MainThread; /* server:0x11760c74 */
extern int srv_NextId;           /* server:0x1003126c */
extern unsigned long srv_NextClock;  /* server:0x101db6d0 */
extern char srv_TalkText[40];       /* server:0x10027ab0 */

/* server:0x10008cb0, the DLL entry (LIBCMT's _DllMainCRTStartup calls it): nothing to do */

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) { return TRUE; }

/* removed by /OPT:REF: a function of this file before srv_Talk that called Sleep. Evidence: the IAT order (LINK's VC6
   qsort of the loaded import thunks) is the image's for KERNEL32 only when server_main.obj lists Sleep before
   srv_Talk's GetTickCount among its externals (the compiler lists them function by function in source order);
   no earlier object references Sleep. Its name, purpose and body are ours, the minimum the evidence asks for */

void srv_WaitReady(void) {
  int i;

  for (i = 0; i < 200; i++) {
    if (srv_Ready != 0)
      return;
    Sleep(15);
  }
}

/* unlinked, removed by /OPT:REF: the connection test that sent srv_TalkText to every connection as a chat line
   (message 0x4b). Evidence: LIBCMT's memmove.obj, which nothing surviving calls, sits in the image right after
   toupper.obj (vfs) and before thread.obj (Init's _beginthread): .text 0x100197c0, and its empty 16-aligned .data
   puts dllcrt0's _aexit_rtn at 0x1002e3e0, 12 bytes after fpinit's .data. vfs.c and zutil.c cannot hold that call
   (the exe would pull memmove.obj early too), so a server function defined before Init did. The body is ours; its
   COMDAT key (raw 160, 6 relocations) keeps /OPT:ICF's survivors: a_map.obj's static strncnt (0x1001df35) stays,
   a_cmp's folds (raw 112 / 144 bodies keep a_cmp's and shift LIBCMT's .text from isctype on by -0x2b) */

int srv_Talk(void) {
  G17MSG m;
  int i;

  m.type = CMMSG_CHAT;
  m.sender = CM_SENDER_SERVER;
  m.idx = CM_UNSEQUENCED;
  m.next7 = 0;
  memset(m.chat.to, 0, sizeof(m.chat.to));
  memmove(m.chat.text, srv_TalkText, sizeof(srv_TalkText));
  for (i = 0; i < SRV_CONNS; i++) {
    if (srv_Conns[i].flags != 0) {
      m.chat.to[0] = srv_Conns[i].id;
      if (srv_PushSend(&srv_Conns[i], &m) == -1)
        return -1;
      srv_Conns[i].timeout = GetTickCount() + 10000;
    }
  }
  return 0;
}

/* server:0x10008cc0, export Init: starts the server thread srv_Main on the network game record hdr; 1: started */

int Init(NETHDR *hdr) {
  srv_MainThread = _beginthread(srv_Main, 0, hdr);
  return srv_MainThread != (unsigned long)-1;
}

/* server:0x10008cf0, export Exit: asks the server thread to end and waits until it has */

void Exit(void) {
  if (srv_MainThread != 0) {
    srv_Quit = 1;
    do
      Sleep(10);
    while (srv_Quit != 0);
  }
}

/* the port's TIMESCALE=<n> of the game's command line (tools/netsim.zig --timescale): the game clock runs n times
   faster, a minute every cm_SpeedTick / n ms, and the relay loop sleeps 15 / n ms; the games' time bases run n times
   faster too (sdl3_TimeScale) */
static int srv_TimeScale(void) {
  static int scale;

  if (scale == 0) {
    char cmd[0x400];
    const char *p;

    strncpy(cmd, GetCommandLineA(), sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = 0;
    strupr(cmd);
    p = strstr(cmd, "TIMESCALE=");
    scale = p != 0 ? atoi(p + 10) : 1;
    if (scale < 1)
      scale = 1;
  }
  return scale;
}

/* the port's network trace of the server thread (the game's NETTRACE on the command line, as the game's own trace
   in netsum.c): nettrace-server-<process id>.log, its phases with the milliseconds since the first line */
static FILE *srv_TraceFile;
static int srv_TraceChecked;
static unsigned long srv_TraceStart;

static void srv_VTrace(const char *fmt, va_list ap) {
  if (!srv_TraceChecked) {
    char cmd[0x400], path[64];

    srv_TraceChecked = 1;
    strncpy(cmd, GetCommandLineA(), sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = 0;
    strupr(cmd);
    if (strstr(cmd, "NETTRACE") != 0) {
      sprintf(path, "nettrace-server-%lu.log", (unsigned long)GetCurrentProcessId());
      srv_TraceFile = fopen(path, "w");
      srv_TraceStart = timeGetTime();
    }
  }
  if (srv_TraceFile == 0)
    return;
  fprintf(srv_TraceFile, "%8lu ", (unsigned long)(timeGetTime() - srv_TraceStart));
  vfprintf(srv_TraceFile, fmt, ap);
  fputc('\n', srv_TraceFile);
  fflush(srv_TraceFile);
}

static void srv_Trace(const char *fmt, ...) {
  va_list ap;

  va_start(ap, fmt);
  srv_VTrace(fmt, ap);
  va_end(ap);
}

/* the connections' flags (SRV_*), for the trace */
static void srv_TraceConns(const char *what) {
  int i;
  char line[0x200]; /* 8 connections of at most 40 characters */
  int k = 0;

  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags != 0)
      k += sprintf(line + k, " [%d] id=%d flags=0x%x", i, srv_Conns[i].id, srv_Conns[i].flags);
  line[k] = 0;
  srv_Trace("%s:%s", what, line);
}

/* the save header's flags (LSHDR.flags) the server reads, and the versions of the fields before its clock
   (ls.c ls_ReadSaveHeader) */
#define SRV_SAVE_NETWORK 2         /* a network start: the original's ls_ReceiveGame read the game only with it */
#define SRV_SAVE_KEPT 4            /* the server does not pass the game on */
#define SRV_SAVE_OLDEST 0x10013    /* the oldest and newest version ls_ReceiveGame read */
#define SRV_SAVE_NEWEST 0x1005a
#define SRV_SAVE_HAS_CLOCK 0x10028 /* the header holds the clock from this version on */
#define SRV_SAVE_HAS_PLAYERS 0x10033 /* and the player count before it from this one on */

/* the game clock, a minute per cm_SpeedTick: the day ends at SRV_DAY_END_HOUR, the next starts at SRV_DAY_START_HOUR */
#define SRV_DAY_END_HOUR 23
#define SRV_DAY_START_HOUR 6
#define SRV_MINUTES 60
#define SRV_HOURS 24

/* the port's: all the server keeps of the host's save game, which the original read whole into its own copy of the
   game (ls_ReceiveGame, gone with that copy): the header's flags and the clock the game starts at. The header's
   clock is ai_Time_rec, as the body's that ls_SaveGame writes after it; a save older than SRV_SAVE_HAS_CLOCK has it
   only in the body, after the variable header: the clock then starts at 0 (no such save comes from the port, which
   writes SRV_SAVE_NEWEST, or from the cities' .net files, 0x10056) */
static unsigned char srv_SaveFlags;
static AITIME srv_Clock;

/* the save game's flags and clock from srv_Load.buf, a gzip image or plain (vfs_MemOpen tells them apart) */
static void srv_ReadSaveStart(void) {
  VFSFILE *h;
  LSHDR hd;
  int ok;

  memset(&hd, 0, sizeof(hd));
  h = vfs_MemOpen((unsigned char *)srv_Load.buf, srv_Load.size, "rb");
  if (h == 0) {
    srv_Trace("the host's game cannot be opened");
    return;
  }
  ok = vfs_fread(&hd.version, sizeof(hd.version), 1, h) > 0 && vfs_fread(&hd.flags, sizeof(hd.flags), 1, h) > 0;
  srv_SaveFlags = hd.flags;
  ok = ok && (hd.flags & SRV_SAVE_NETWORK) != 0 && hd.version >= SRV_SAVE_OLDEST && hd.version <= SRV_SAVE_NEWEST &&
       hd.version >= SRV_SAVE_HAS_CLOCK;
  ok = ok && vfs_fread(hd.player, sizeof(hd.player), 1, h) > 0 &&
       vfs_fread(hd.playerWords, sizeof(hd.playerWords), 1, h) > 0 &&
       vfs_fread(&hd.playerByte, sizeof(hd.playerByte), 1, h) > 0;
  if (ok && hd.version >= SRV_SAVE_HAS_PLAYERS)
    ok = vfs_fread(&hd.players, sizeof(hd.players), 1, h) > 0;
  ok = ok && vfs_fread(&hd.time, sizeof(hd.time), 1, h) > 0;
  if (ok)
    srv_Clock = hd.time;
  vfs_fclose(h);
  srv_Trace("the host's game: version 0x%x, flags 0x%x, %s year %d %d:%02d", hd.version, hd.flags,
            ok ? "the clock at" : "no clock, starts at", srv_Clock.year, srv_Clock.hour, srv_Clock.min);
}

/* gm_AddTime (f3gmt.c) of one minute */
static void srv_AddMinute(AITIME *c) {
  int h;

  c->min += c->sec / SRV_MINUTES;
  c->sec %= SRV_MINUTES;
  c->min += 1;
  c->hour += c->min / SRV_MINUTES;
  c->min %= SRV_MINUTES;
  h = c->hour;
  while (h >= SRV_HOURS) {
    h -= SRV_HOURS;
    c->year++;
  }
  c->hour = h;
}

/* server:0x10008d20, the server thread: reads the port from game.ini, starts the listening socket,
   announces the game every 3 s until all players are connected and joined, has the host upload the save game and
   passes it on, then runs the game clock (a minute per cm_SpeedTick) and relays the messages until Exit */

void srv_Main(void *arg) {
  NETHDR *game;
  NETHDR hdr;
  G17MSG m;
  G17MSG m2;
  char buf[0x40];
  int n;
  int i;
  int j;
  int done;
  int wait;
  int first;
  unsigned int count;
  unsigned long last;
  unsigned long now;

  last = 0;
  n = 0;
  GetModuleFileNameA(0, srv_IniName, 0x104);
  strcpy(strrchr(srv_IniName, '\\'), "\\game.ini");
  srv_Port = GetPrivateProfileIntA("Config", "Port", NET_DEFAULT_PORT, srv_IniName);
  srv_MaxConns = 2;
  game = arg;
  hdr = *game;
  if (hdr.version == NETHDR_NEW) {
    hdr.joined = 0;
    srv_MaxConns = hdr.players;
  } else if (hdr.version == NETHDR_SAVED) {
    hdr.joined = 0;
    srv_MaxConns = hdr.players;
  }
  srv_Start();
  srv_Trace("start: port %d, waits for %d connection(s), header version 0x%x", srv_Port, srv_MaxConns, hdr.version);
  sprintf(buf, "Waiting for %li Connection(s)\n", srv_MaxConns);
  srand(timeGetTime());
  done = 0;
  do {
    if (srv_Quit != 0)
      break;
    count = 0;
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags != 0)
        count++;
    srv_Accept();
    {
      /* the port's trace: a line when the connections or their flags change */
      static unsigned int traced[SRV_CONNS];
      int changed = 0;

      for (i = 0; i < SRV_CONNS; i++)
        if (traced[i] != srv_Conns[i].flags) {
          traced[i] = srv_Conns[i].flags;
          changed = 1;
        }
      if (changed)
        srv_TraceConns("wait");
    }
    if (count == (unsigned int)srv_MaxConns) {
      done = 1;
      for (i = 0; i < SRV_CONNS; i++)
        if (srv_Conns[i].flags != 0 && (srv_Conns[i].flags & SRV_JOINED) == 0) {
          done = 0;
          break;
        }
    }
    if (timeGetTime() - last > SRV_ANNOUNCE_MS || done) {
      hdr.joined = (unsigned char)count;
      udp_Announce(UDP_PORT, &hdr);
      last = timeGetTime();
    }
    if (srv_Receive() == -1 || srv_Send() == -1)
      goto fail;
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags & SRV_CLOSING) {
        if (srv_Conns[i].flags & SRV_HOST)
          goto fail;
        srv_Close(&srv_Conns[i]);
      }
    Sleep(15);
  } while (!done);
  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags & SRV_USED)
      srv_Conns[i].flags = (srv_Conns[i].flags & ~SRV_LOBBY) | SRV_GAME | SRV_SENDGAME;
  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags & SRV_HOST) {
      srv_Conns[i].flags |= SRV_LOADER;
      goto found;
    }
  srv_Shutdown();
found:
  srv_TraceConns("all joined, sends the net flags");
  Sleep(2000);
  j = 0;
  for (i = 0; i < SRV_CONNS; i++) {
    if (srv_Conns[i].flags != 0) {
      m.type = CMMSG_NETFLAGS;
      m.sender = CM_SENDER_SERVER;
      m.idx = CM_UNSEQUENCED;
      m.next7 = 0;
      m.data[0] = (srv_Conns[i].flags & SRV_LOADER) ? CM_NET_HOST | CM_NET_MASTER : CM_NET_JOINED;
      if (srv_PushSend(&srv_Conns[i], &m) == -1)
        goto fail;
      m.type = CMMSG_SYS;
      m.sender = CM_SENDER_SERVER;
      m.idx = CM_UNSEQUENCED;
      m.next7 = 0;
      m.sys.kind = CMSYS_NET_PLAYER;
      m.sys.arg[0] = j++;
      if (srv_PushSend(&srv_Conns[i], &m) == -1)
        goto fail;
    }
  }
  do {
    if (srv_Quit != 0)
      break;
    done = 1;
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags & SRV_LOADER) {
        done = 0;
        break;
      }
    if (srv_Receive() == -1 || srv_Send() == -1)
      goto fail;
    if (n++ % 16 == 0)
      Sleep(15);
  } while (!done);
  srv_Trace("the host's game is in (%u bytes)", srv_Load.size);
  srv_ReadSaveStart();
  n = 0;
  if ((srv_SaveFlags & SRV_SAVE_KEPT) == 0) {
    done = 0;
    while (!done) {
      done = 1;
      for (i = 0; i < SRV_CONNS; i++) {
        if (srv_Conns[i].flags & SRV_SENDGAME) {
          if (srv_Load.sendPos[i] == (unsigned int)-1) {
            m.type = CMMSG_LOAD_SIZE;
            m.sender = CM_SENDER_SERVER;
            m.idx = CM_UNSEQUENCED;
            m.next7 = 0;
            m.load.size = srv_Load.size;
            if (srv_PushSend(&srv_Conns[i], &m) == -1)
              goto fail;
            srv_Load.sendPos[i] = 0;
          } else {
            m.type = CMMSG_LOAD_BLOCK;
            m.sender = CM_SENDER_SERVER;
            m.idx = CM_UNSEQUENCED;
            m.next7 = 0;
            memcpy(m.data, srv_Load.buf + srv_Load.sendPos[i], CM_BLOCK);
            if (srv_PushSend(&srv_Conns[i], &m) != -1)
              srv_Load.sendPos[i] += CM_BLOCK;
            if (srv_Load.sendPos[i] >= srv_Load.size)
              srv_Conns[i].flags &= ~SRV_SENDGAME;
          }
          done = 0;
        }
      }
      if (srv_Receive() == -1 || srv_Send() == -1)
        goto fail;
      if (n++ % 16 == 0)
        Sleep(15);
    }
  } else {
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags & SRV_SENDGAME)
        srv_Conns[i].flags &= ~SRV_SENDGAME;
  }
  srv_Trace("the game is sent on (header flags 0x%x)", srv_SaveFlags);
  mem_Free(srv_Load.buf);
  srv_Load.buf = 0;
  srv_Load.size = 0;
  if ((srv_SaveFlags & SRV_SAVE_KEPT) == 0) {
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags & SRV_USED)
        srv_Conns[i].flags |= SRV_LOADING;
    do {
      done = 1;
      for (i = 0; done && i < 8; i++)
        if (srv_Conns[i].flags & SRV_LOADING)
          done = 0;
      if (srv_Receive() == -1 || srv_Send() == -1)
        goto fail;
      if (n++ % 16 == 0)
        Sleep(15);
    } while (!done);
  }
  srv_TraceConns("all loaded, sends the start flag");
  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags & SRV_USED) {
      m2.type = CMMSG_NETFLAGS;
      m2.sender = CM_SENDER_SERVER;
      m2.idx = CM_UNSEQUENCED;
      m2.next7 = 0;
      m2.data[0] = CM_NET_STARTED;
      if (srv_PushSend(&srv_Conns[i], &m2) == -1)
        goto fail;
    }
  while (srv_Quit == 0) {
    Sleep(15 / srv_TimeScale()); /* the port's TIMESCALE */
    now = GetTickCount();
    if (srv_Ready == 0) {
      /* the port's trace: until the clock runs, a line when the connections' flags change (the sync barrier) */
      static unsigned int traced[SRV_CONNS];
      int changed = 0;

      for (i = 0; i < SRV_CONNS; i++)
        if (traced[i] != srv_Conns[i].flags) {
          traced[i] = srv_Conns[i].flags;
          changed = 1;
        }
      if (changed)
        srv_TraceConns("game");
    }
    wait = 0;
    for (i = 0; i < SRV_CONNS; i++)
      if (srv_Conns[i].flags != 0 && (srv_Conns[i].flags & SRV_SYNC)) {
        wait = 1;
        break;
      }
    if (wait) {
      wait = 0;
      for (i = 0; i < SRV_CONNS; i++)
        if (srv_Conns[i].flags != 0 && (srv_Conns[i].flags & SRV_SYNC) == 0) {
          wait = 1;
          break;
        }
    }
    if (!wait)
      for (i = 0; i < SRV_CONNS; i++)
        if (srv_Conns[i].flags != 0 && (srv_Conns[i].flags & SRV_SYNC)) {
          srv_Conns[i].flags &= ~SRV_SYNC;
          if (srv_PushSend(&srv_Conns[i], &srv_Conns[i].sync) == -1)
            goto fail;
        }
    if (srv_Ready == 0) {
      if (wait == 0) {
        srv_Ready = 1;
        for (i = 0; i < SRV_CONNS; i++)
          if (srv_Conns[i].flags != 0 && (srv_Conns[i].flags & SRV_LOBBY_READY) == 0)
            srv_Ready = 0;
        if (srv_Ready != 0) {
          srv_TraceConns("all ready, the clock starts");
          for (i = 0; i < SRV_CONNS; i++)
            if (srv_Conns[i].flags != 0)
              srv_Conns[i].flags &= ~SRV_LOBBY_READY;
          srv_NextClock = now;
          goto tick;
        }
      }
    } else if (wait == 0 && srv_NextClock <= now) {
    tick:
      srv_AddMinute(&srv_Clock);
      for (i = 0; i < SRV_CONNS; i++)
        if (srv_Conns[i].flags != 0) {
          m.type = CMMSG_TIME;
          m.sender = CM_SENDER_SERVER;
          m.idx = CM_UNSEQUENCED;
          m.next7 = 0;
          m.time = srv_Clock;
          if (srv_PushSend(&srv_Conns[i], &m) == -1)
            goto fail;
        }
      if (srv_Clock.hour >= SRV_DAY_END_HOUR) {
        first = 1;
        for (i = 0; i < SRV_CONNS; i++)
          if (srv_Conns[i].flags != 0) {
            m2.type = CMMSG_SYS;
            m2.sender = CM_SENDER_SERVER;
            m2.idx = CM_UNSEQUENCED;
            m2.next7 = 0;
            m2.sys.kind = CMSYS_DAY_END;
            if (first) {
              m2.sys.arg[0] = 1;
              first = 0;
            } else
              m2.sys.arg[0] = 0;
            if (srv_PushSend(&srv_Conns[i], &m2) == -1)
              goto fail;
            srv_Ready = 0;
          }
        srv_Clock.year++;
        srv_Clock.hour = SRV_DAY_START_HOUR;
        srv_Clock.min = 0;
        srv_Clock.sec = 0;
      }
      srv_NextClock += cm_SpeedTick / srv_TimeScale(); /* the port's TIMESCALE */
    }
    if (srv_Receive() == -1 || srv_Send() == -1 || srv_Exec() == -1)
      goto fail;
  }
  srv_Quit = 0;
  return;
fail:
  srv_TraceConns("fails, shuts down");
  srv_Shutdown();
}

/* server:0x10009590, starts the server: the thread's priority, the error handler (srv_Shutdown on a crash), the
   memory and the listening socket on srv_Port. The original loaded the game tables from game.ini's General/GamePath
   and reset the characters and offices of its copy of the game here; the port's server keeps no game */

void srv_Start(void) {
  HANDLE h;

  h = GetCurrentThread();
  SetThreadPriority(h, THREAD_PRIORITY_HIGHEST);
  err_Init(srv_Shutdown, 0, 0, 3);
  mem_Init(0x7fa6);
  srv_Listener = srv_Open(srv_Port);
  if (srv_Listener != (unsigned int)-1)
    srv_Ready = 0;
}

/* server:0x10009660, empties the eight connections and opens the non-blocking listening TCP socket on port; the
   SOCKET, -1 on failure */

unsigned int srv_Open(int port) {
  int opt;
  struct sockaddr_in addr;
  WSADATA wsa;
  unsigned int s;
  int i;

  for (i = 0; i < SRV_CONNS; i++) {
    srv_Conns[i].flags = 0;
    srv_Conns[i].s = (unsigned int)-1;
  }
  WSAStartup(MAKEWORD(1, 1), &wsa);
  s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == (unsigned int)-1)
    goto cleanup;
  opt = 1;
  if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char *)&opt, sizeof(opt)) == -1)
    goto close;
  opt = 1;
  if (setsockopt(s, SOL_SOCKET, SO_DONTLINGER, (char *)&opt, sizeof(opt)) == -1)
    goto close;
  opt = 0x20000;
  if (setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char *)&opt, sizeof(opt)) == -1)
    goto close;
  opt = 0x20000;
  if (setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char *)&opt, sizeof(opt)) == -1)
    goto close;
  opt = 1;
  if (ioctlsocket(s, FIONBIO, (unsigned long *)&opt) == -1)
    goto close;
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = 0;
  addr.sin_port = htons((unsigned short)port);
  if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    goto close;
  if (listen(s, 5) == -1)
    goto close;
  return s;
close:
  shutdown(s, 2);
  closesocket(s);
cleanup:
  WSACleanup();
  return (unsigned int)-1;
}

/* server:0x100097d0, closes the connections and the listening socket (the thread's end on an error, err_Init's
   callback) */

void srv_Shutdown(void) {
  int i;

  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags != 0) {
      shutdown(srv_Conns[i].s, 2);
      closesocket(srv_Conns[i].s);
    }
  shutdown(srv_Listener, 2);
  closesocket(srv_Listener);
  WSACleanup();
  mem_Exit();
  err_Exit();
}

/* server:0x10009840, accepts a waiting connection into the first free slot (the first slot is the host), else into
   srv_Surplus; its SOCKET, -1: none */

int srv_Accept(void) {
  int opt;
  int len;
  struct sockaddr_in addr;
  char buf[0x100];
  SRVCLIENT *c;
  unsigned int s;
  int i, j;

  if (srv_Listener == (unsigned int)-1)
    return -1;
  c = 0;
  for (i = 0; i < SRV_CONNS; i++)
    if (srv_Conns[i].flags == 0) {
      c = &srv_Conns[i];
      break;
    }
  if (c == 0 && srv_Surplus.flags == 0)
    c = &srv_Surplus;
  if (c == 0)
    return -1;
  len = sizeof(addr);
  s = accept(srv_Listener, (struct sockaddr *)&addr, &len);
  if (s == (unsigned int)-1)
    return -1;
  opt = 0x10000;
  setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char *)&opt, sizeof(opt));
  opt = 0x10000;
  setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char *)&opt, sizeof(opt));
  c->flags = SRV_NEW | SRV_TXFREE | SRV_HELLO | SRV_USED;
  c->id = ++srv_NextId;
  memset(&c->player, 0, sizeof(c->player));
  c->player.id = c->id;
  if (i == 0)
    c->flags |= SRV_HOST;
  c->s = s;
  c->rxlen = 0;
  c->txlen = 0;
  c->u14e = 0x19;
  c->timeout = GetTickCount() + SRV_TIMEOUT_MS;
  for (j = 0; j < CM_RX_RECORDS; j++) {
    c->rxPool[j].type = CMMSG_NONE;
    c->txPool[j].type = CMMSG_NONE;
    if (j == 0) {
      c->rxPool[j].prev = 0;
      c->txPool[j].prev = 0;
    } else {
      c->rxPool[j].prev = &c->rxPool[j - 1];
      c->txPool[j].prev = &c->txPool[j - 1];
    }
    if (j < CM_RX_RECORDS - 1) {
      c->rxPool[j].next = &c->rxPool[j + 1];
      c->txPool[j].next = &c->txPool[j + 1];
    } else {
      c->rxPool[j].next = 0;
      c->txPool[j].next = 0;
    }
  }
  c->rxFree = c->rxPool;
  c->txFree = c->txPool;
  c->rxq = 0;
  c->txq = 0;
  sprintf(buf, "New Connection from %li.%li.%li.%li\n", addr.sin_addr.S_un.S_un_b.s_b1,
          addr.sin_addr.S_un.S_un_b.s_b2, addr.sin_addr.S_un.S_un_b.s_b3, addr.sin_addr.S_un.S_un_b.s_b4);
  return s;
}

/* server:0x10009a70, closes the connection c and empties its slot */

int srv_Close(SRVCLIENT *c) {
  shutdown(c->s, 2);
  closesocket(c->s);
  c->flags = 0;
  c->s = (unsigned int)-1;
  c->id = 0;
  memset(&c->player, 0, sizeof(c->player));
  return 0;
}

/* server:0x10009ac0, receives what is there of c's message rx (its 3-byte head, then the rest up to its size); a
   whole message sets SRV_RXDONE. -1: the connection failed or timed out (closed) */

int srv_RecvPacket(SRVCLIENT *c) {
  int n;
  int err;

  if (c->flags & SRV_RXDONE)
    return 0;
  if (c->rxlen < 3) {
    n = recv(c->s, (char *)&c->rx + c->rxlen, 3 - c->rxlen, 0);
    if (n == 0) {
      if (c->timeout < GetTickCount()) {
        srv_Close(c);
        return -1;
      }
      return 0;
    }
    if (n == -1) {
      err = WSAGetLastError();
      if (err == WSAEWOULDBLOCK)
        return 0;
      srv_NetError(err);
      srv_Close(c);
      return -1;
    }
  }
  c->rxlen += n;
  if (c->rxlen < 3)
    return 0;
  n = recv(c->s, (char *)&c->rx + c->rxlen, c->rx.size - c->rxlen, 0);
  if (n == 0) {
    if (c->timeout < GetTickCount()) {
      srv_Close(c);
      return -1;
    }
    return 0;
  }
  if (n == -1) {
    err = WSAGetLastError();
    if (err == WSAEWOULDBLOCK)
      return 0;
    srv_NetError(err);
    srv_Close(c);
    return -1;
  }
  c->rxlen += n;
  c->timeout = GetTickCount() + SRV_TIMEOUT_MS;
  if (c->rxlen == c->rx.size) {
    c->rxlen = 0;
    c->flags |= SRV_RXDONE;
  }
  return 0;
}

/* server:0x10009be0, sends what it can of c's message tx; all of it sent sets SRV_TXFREE. -1: the connection failed
   or timed out (closed) */

int srv_SendPacket(SRVCLIENT *c) {
  int n;

  if (c->flags & SRV_TXFREE)
    return 0;
  n = send(c->s, (char *)&c->tx + c->txlen, c->tx.size - c->txlen, 0);
  if (n == 0) {
    if (c->timeout < GetTickCount()) {
      srv_Close(c);
      return -1;
    }
    return 0;
  }
  if (n == -1) {
    if (WSAGetLastError() == WSAEWOULDBLOCK)
      return 0;
    srv_Close(c);
    return -1;
  }
  if (n > 0) {
    c->txlen += n;
    c->timeout = GetTickCount() + SRV_TIMEOUT_MS;
    if (c->txlen == c->tx.size) {
      c->txlen = 0;
      c->flags |= SRV_TXFREE;
    }
  }
  return 0;
}

/* server:0x10009ca0, receives the connections' messages: the hello (3) is answered with the client's id, the lobby
   (0x5f) goes to lb_ExLobbyServerCommand, the host's save game (8 / 9) into srv_Load, the rest into the
   connection's receive queue; srv_Surplus gets message 2 and is closed. -1: a connection failed */

int srv_Receive(void) {
  int i, n;
  G17MSG m;
  char buf[0x100];
  char buf2[0x100];

  for (i = 0; i < SRV_CONNS; i++) {
    if (srv_Conns[i].flags & SRV_USED) {
      while (srv_Conns[i].flags & SRV_USED) {
        n = srv_RecvPacket(&srv_Conns[i]);
        if (n == -1 || (srv_Conns[i].flags & SRV_RXDONE) == 0)
          break;
        if (srv_Conns[i].flags & SRV_HELLO) {
          if (srv_Conns[i].rx.type == CMMSG_HELLO) {
            srv_Conns[i].rx.hello.lobbyId = srv_Conns[i].id;
            if (srv_Conns[i].flags & SRV_HOST)
              srv_Conns[i].rx.hello.value = CM_HELLO_HOST;
            else
              srv_Conns[i].rx.hello.value = CM_HELLO_JOINED;
            if (srv_PushSend(&srv_Conns[i], &srv_Conns[i].rx) == -1)
              return -1;
          }
          srv_Conns[i].flags = (srv_Conns[i].flags & ~(SRV_RXDONE | SRV_HELLO)) | SRV_LOBBY;
        } else if (srv_Conns[i].flags & SRV_LOBBY) {
          if (srv_Conns[i].rx.type == CMMSG_LOBBY) {
            if (lb_ExLobbyServerCommand(&srv_Conns[i], &srv_Conns[i].rx) == -1)
              return -1;
            sprintf(buf, "status after lb_ExLobbyServerCommand: %i", srv_Conns[i].flags);
          }
          srv_Conns[i].flags &= ~SRV_RXDONE;
          sprintf(buf, "leaving lobby branch: %i", srv_Conns[i].flags);
        } else if (srv_Conns[i].flags & SRV_LOADER) {
          if (srv_Conns[i].rx.type == CMMSG_LOAD_SIZE) {
            srv_Load.size = srv_Conns[i].rx.load.size;
            srv_Load.received = 0;
            memset(srv_Load.sendPos, 0xff, sizeof(srv_Load.sendPos));
            srv_Load.buf = mem_Alloc(srv_Conns[i].rx.load.size, "srv_LoadBuf");
          } else if (srv_Conns[i].rx.type == CMMSG_LOAD_BLOCK) {
            memcpy(srv_Load.buf + srv_Load.received, srv_Conns[i].rx.data, CM_BLOCK);
            srv_Load.received += CM_BLOCK;
          }
          if (srv_Load.received >= srv_Load.size)
            srv_Conns[i].flags &= ~SRV_LOADER;
          srv_Conns[i].flags &= ~SRV_RXDONE;
        } else if (srv_Conns[i].flags & SRV_SENDGAME) {
          sprintf(buf2, "Unexpected Request from connection nr %i", i);
          srv_Conns[i].flags &= ~SRV_RXDONE;
          m.type = CMMSG_REFUSED;
          if (srv_PushSend(&srv_Conns[i], &m) == -1)
            return -1;
        } else if (srv_Conns[i].flags & SRV_LOADING) {
          srv_Conns[i].rx.sender = (unsigned char)i;
          if (srv_PushRecv(&srv_Conns[i], &srv_Conns[i].rx) != 0)
            return -1;
          srv_Conns[i].flags &= ~(SRV_RXDONE | SRV_LOADING);
        } else {
          srv_Conns[i].rx.sender = (unsigned char)i;
          if (srv_PushRecv(&srv_Conns[i], &srv_Conns[i].rx) != 0)
            return -1;
          srv_Conns[i].flags &= ~SRV_RXDONE;
        }
      }
      if (n == -1)
        return -1;
    }
  }
  while (srv_Surplus.flags & SRV_USED) {
    if (srv_RecvPacket(&srv_Surplus) == -1)
      break;
    if (srv_Surplus.flags & SRV_RXDONE) {
      m.type = CMMSG_REFUSED;
      srv_PushSend(&srv_Surplus, &m);
      srv_Close(&srv_Surplus);
      break;
    }
  }
  return 0;
}

/* server:0x10009f70, sends the connections' messages: the next of the send queue into tx whenever tx is sent. -1: a
   connection failed */

int srv_Send(void) {
  int i, n;
  G17MSG *m;

  for (i = 0; i < SRV_CONNS; i++) {
    if (srv_Conns[i].flags & SRV_USED) {
      n = srv_SendPacket(&srv_Conns[i]);
      while (n != -1 && srv_Conns[i].txq != 0 && (srv_Conns[i].flags & SRV_TXFREE)) {
        m = srv_Conns[i].txq;
        srv_Conns[i].tx = *m;
        srv_FreeSent(&srv_Conns[i], m);
        srv_Conns[i].flags &= ~SRV_TXFREE;
        n = srv_SendPacket(&srv_Conns[i]);
      }
      if (n == -1)
        return -1;
    }
  }
  return 0;
}

/* server:0x1000a000, appends a copy of src to c's receive queue (cm_EnqueueReceived's twin); -1: no free record */

int srv_PushRecv(SRVCLIENT *c, G17MSG *src) {
  G17MSG *m, *p;

  m = c->rxFree;
  if (m == 0)
    return -1;
  c->rxFree = m->next;
  *m = *src;
  m->size = cm_MessageSize(m);
  if (c->rxq != 0) {
    for (p = c->rxq; p->next != 0; p = p->next)
      ;
    m->prev = p;
    m->next = 0;
    p->next = m;
  } else {
    m->prev = 0;
    m->next = 0;
    c->rxq = m;
  }
  return 0;
}

/* server:0x1000a0a0, appends a copy of src to c's send queue; -1: no free record */

int srv_PushSend(SRVCLIENT *c, G17MSG *src) {
  G17MSG *m, *p;

  m = c->txFree;
  if (m == 0)
    return -1;
  c->txFree = m->next;
  *m = *src;
  m->size = cm_MessageSize(m);
  if (c->txq != 0) {
    for (p = c->txq; p->next != 0; p = p->next)
      ;
    m->prev = p;
    m->next = 0;
    p->next = m;
  } else {
    m->prev = 0;
    m->next = 0;
    c->txq = m;
  }
  return 0;
}

/* server:0x1000a140, takes m out of c's send queue and frees it (cm_FreeReceived's twin) */

void srv_FreeSent(SRVCLIENT *c, G17MSG *m) {
  if (m->prev != 0)
    m->prev->next = m->next;
  else
    c->txq = m->next;
  if (m->next != 0)
    m->next->prev = m->prev;
  m->prev = 0;
  m->next = c->txFree;
  c->txFree = m;
}

/* the fastest of the game speeds (cm_SpeedTicks), the highest CMSYS_SPEED level */
#define SRV_FASTEST_SPEED 4

/* the server's share of the original's cm_ExSysMessage (server:0x1000dee0): it notes the sender's end of the lobby's
   round (kind 1) and its sync (kind 0xe) and keeps the game speed (kind 18) */
static void srv_NoteSys(const G17MSG *m) {
  int k;

  if (m->sys.kind == CMSYS_END_ROUND)
    srv_Conns[m->sender].flags |= SRV_LOBBY_READY;
  if (m->sys.kind == CMSYS_SYNC)
    srv_Conns[m->sender].flags |= SRV_SYNC;
  if (m->sys.kind == CMSYS_SPEED) {
    k = m->sys.arg[0];
    if (k >= SRV_FASTEST_SPEED)
      k = SRV_FASTEST_SPEED;
    cm_SpeedTick = cm_SpeedTicks[k];
  }
}

/* server:0x1000a1b0, runs the received messages of each connection (cm_ExecCommands' twin; groups 5..6 checked by
   cm_CheckGroup): a message its handler rejects goes back to its sender as type 2, a sync (0x20 kind 0xe) is kept
   in the sender's sync, any other goes to every connection.
   The port's (src/zig/sim/README.md): the server keeps no game, so it runs no handler or check: every message goes to
   every connection as sent, a group whole once its end is in, and every machine's handler decides by the players'
   state, as in single player, which has no server. A type with no handler on the players' machines is dropped.
   -1: a send queue is full */

int srv_Exec(void) {
  G17MSG *m, *t, *next, *grp;
  int ok, i, j;

  for (i = 0; i < SRV_CONNS; i++) {
    grp = 0;
    for (m = srv_Conns[i].rxq; m != 0; m = next) {
      t = m;
      next = m->next;
      ok = 1;
      if (grp == 0) {
        if (m->type == CMMSG_GROUP_BEGIN)
          grp = m;
      } else if (m->type == CMMSG_GROUP_END) {
        t = grp;
        next = grp->next;
        grp = 0;
      }
      if (grp != 0)
        ok = 0;
      if (ok) {
        if (t == srv_Conns[i].rxq) {
          srv_Conns[i].rxq = next;
        } else {
          t->prev->next = t->next;
          t->next->prev = t->prev;
        }
        t->prev = 0;
        t->next = srv_Conns[i].rxFree;
        srv_Conns[i].rxFree = t;
        if (t->type >= CMMSG_COUNT) {
          srv_Trace("drops: type %d of connection %d, no handler", t->type, t->sender);
          continue;
        }
        if (t->type == CMMSG_SYS)
          srv_NoteSys(t);
        if (t->type == CMMSG_SYS && t->data[0] == CMSYS_SYNC) {
          srv_Conns[t->sender].sync = *t;
        } else {
          if (srv_Conns[t->sender].flags & SRV_USED)
            if (srv_PushSend(&srv_Conns[t->sender], t) == -1)
              return -1;
          t->idx = CM_UNSEQUENCED;
          for (j = 0; j < SRV_CONNS; j++)
            if (j != t->sender && (srv_Conns[j].flags & SRV_USED))
              if (srv_PushSend(&srv_Conns[j], t) == -1)
                return -1;
        }
      }
    }
  }
  return 0;
}

/* server_main's plain .data block opens with a 40-byte text no instruction or pointer of the image refers to (a
   function /OPT:REF removed sent it, by its words a connection test: srv_Talk): 0x10027ab0, right after zutil's last literal
   (the 4 zero bytes before it are the block's 8-alignment: it holds the >= 64-byte path buffers) */
char srv_TalkText[40] = "This is Gilde talking, can you hear me?"; /* server:0x10027ab0 */
/* the rest of this file's plain .data block before its literals (0x10027ce8 ..): a second path buffer with the same
   default and an int 1; no surviving instruction or pointer refers to them: data of functions /OPT:REF removed */
char srv_UnreadPath[0x104] = "\\project\\DieGildeAddon\\game\\"; /* server:0x10027be0, 8-aligned (>= 64 bytes) */
int srv_UnreadOne = 1;                                             /* server:0x10027ce4 */
int srv_NextId = 0;               /* server:0x1003126c, the id of the last connection */
int srv_Quit = 0;                 /* server:0x10031270 */
/* the commons (C1 bucket in parentheses): their order in the image's common group is C1's bucket order of the
   original's names, which are unknown; ours are chosen so that the buckets ascend in the image's address order
   (data commons; ai_NextEventId, bucket 0, and srv_Thread / srv_Clients / .. could not follow srv_Port) */
char srv_IniName[0x104];       /* server:0x101db580 (43), <dll dir>\game.ini */
SRVLOAD srv_Load;              /* server:0x101db6a0 (45), the save game passed on (cm.h) */
unsigned int srv_Listener;     /* server:0x101db6cc (154), the listening socket */
unsigned long srv_NextClock;   /* server:0x101db6d0 (273), GetTickCount() of the clock's next minute */
SRVCLIENT srv_Conns[SRV_CONNS];       /* server:0x101db6e0 (317), the connections */
SRVCLIENT srv_Surplus;         /* server:0x114fca00 (318), a connection beyond the eight, refused */
int srv_MaxConns;              /* server:0x11760c64 (329), the connections to wait for (NETHDR.players, else 2) */
int srv_Port;                  /* server:0x11760c68 (334), game.ini's Config/Port, 0x1d6b */
int srv_Ready;                 /* server:0x11760c70 (680), 1: the clock runs */
unsigned long srv_MainThread;  /* server:0x11760c74 (723), the thread's handle (_beginthread) */
