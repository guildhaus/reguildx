/* The port's guard of the World (include/worldguard.h). */
#define WORLD_STORAGE
#include "worldguard.h"
#include "world.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include <dbghelp.h>
#include "netsum.h"
#include "crash.h"

/* the section's bounds: lld sorts .world$a before .world$m before .world$z into one section, which begins on a page */
#pragma clang section bss = ".world$a"
char worldguard_Begin[1];
#pragma clang section bss = ".world$z"
char worldguard_End[1];
#pragma clang section bss = ""

/* a debug build finds the writes with every run; a player's build has no cost */
#ifdef NDEBUG
static int wg_Mode = 0;
#else
static int wg_Mode = 1;
#endif
static int wg_Armed;
static int wg_Depth;
static char *wg_Lo;
static SIZE_T wg_Len;
static unsigned wg_Toggles;
static LONGLONG wg_Ticks;

static void wg_Protect(DWORD prot) {
  DWORD old;
  LARGE_INTEGER t0, t1;

  QueryPerformanceCounter(&t0);
  if (!VirtualProtect(wg_Lo, wg_Len, prot, &old)) {
    char msg[256];
    DWORD err = GetLastError();

    /* the section left as it was would make the next legal write a stray one: the game ends on the cause. The
       "environment: " start is netsim's sign (tools/netsim.zig checkEnds) */
    crash_Panic(msg, (unsigned)snprintf(msg, sizeof(msg),
                                        "environment: worldguard: VirtualProtect failed with error %lu%s: the "
                                        "machine's failure, not the game's",
                                        err, err == ERROR_COMMITMENT_LIMIT ? " (the system's commit limit)" : ""));
  }
  QueryPerformanceCounter(&t1);
  wg_Ticks += t1.QuadPart - t0.QuadPart;
  wg_Toggles++;
}

void worldguard_Arm(void) {
  if (wg_Mode == 0 || wg_Armed)
    return;
  wg_Armed = 1;
  if (wg_Depth == 0)
    wg_Protect(PAGE_READONLY);
}

void worldguard_Disarm(void) {
  if (!wg_Armed)
    return;
  wg_Armed = 0;
  if (wg_Depth == 0)
    wg_Protect(PAGE_READWRITE);
}

void worldguard_Open(void) {
  if (wg_Depth++ == 0 && wg_Armed)
    wg_Protect(PAGE_READWRITE);
}

void worldguard_Close(void) {
  if (--wg_Depth == 0 && wg_Armed)
    wg_Protect(PAGE_READONLY);
}

int worldguard_AtWritePoint(void) { return wg_Depth > 0; }

int worldguard_Suspend(void) {
  int depth = wg_Depth;

  if (depth > 0) {
    wg_Depth = 1;
    worldguard_Close();
  }
  return depth;
}

void worldguard_Resume(int depth) {
  if (depth > 0) {
    worldguard_Open();
    wg_Depth = depth;
  }
}

void worldguard_Minute(void) {
  LARGE_INTEGER f;
  static unsigned minutes;

  if (!wg_Armed || ++minutes % 600 != 0)
    return;
  QueryPerformanceFrequency(&f);
  netsum_Trace("worldguard: %u minutes, %u toggles, %.3f ms a minute in VirtualProtect", minutes, wg_Toggles,
               (double)wg_Ticks * 1000.0 / (double)f.QuadPart / minutes);
}

/* the log's names of code addresses: dbghelp's, resolved at the first write */
typedef BOOL(WINAPI *WGSYMINIT)(HANDLE, PCSTR, BOOL);
typedef BOOL(WINAPI *WGSYMFROMADDR)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
typedef BOOL(WINAPI *WGSYMLINE)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);
static WGSYMFROMADDR wg_SymFromAddr;
static WGSYMLINE wg_SymLine;

static void wg_SymInit(void) {
  static int done;
  HMODULE h;
  WGSYMINIT init;

  if (done)
    return;
  done = 1;
  h = LoadLibraryA("dbghelp.dll");
  if (h == 0)
    return;
  init = (WGSYMINIT)GetProcAddress(h, "SymInitialize");
  wg_SymFromAddr = (WGSYMFROMADDR)GetProcAddress(h, "SymFromAddr");
  wg_SymLine = (WGSYMLINE)GetProcAddress(h, "SymGetLineFromAddr64");
  if (init == 0 || !init(GetCurrentProcess(), 0, TRUE))
    wg_SymFromAddr = 0;
}

static int wg_Code(char *out, int n, DWORD addr) {
  struct {
    SYMBOL_INFO info;
    char name[200];
  } sym;
  IMAGEHLP_LINE64 line;
  DWORD64 disp = 0;
  DWORD ldisp = 0;
  const char *file;

  memset(&sym, 0, sizeof(sym));
  sym.info.SizeOfStruct = sizeof(SYMBOL_INFO);
  sym.info.MaxNameLen = sizeof(sym.name);
  if (wg_SymFromAddr == 0 || !wg_SymFromAddr(GetCurrentProcess(), addr, &disp, &sym.info))
    return snprintf(out, n, "reguildx+0x%lx", addr - (DWORD)(UINT_PTR)GetModuleHandleA(0));
  memset(&line, 0, sizeof(line));
  line.SizeOfStruct = sizeof(line);
  if (wg_SymLine == 0 || !wg_SymLine(GetCurrentProcess(), addr, &ldisp, &line))
    return snprintf(out, n, "%s+0x%llx", sym.info.Name, disp);
  file = strrchr(line.FileName, '\\');
  return snprintf(out, n, "%s (%s:%lu)", sym.info.Name, file != 0 ? file + 1 : line.FileName, line.LineNumber);
}

/* the global at p and p's place in it */
static int wg_Name(char *out, int n, const char *p) {
  const WORLDGUARDSYM *s;

  for (s = worldguard_ZigGlobals; s->name != 0; s++)
    if (p >= (const char *)s->addr && p < (const char *)s->addr + s->size) {
      unsigned off = (unsigned)(p - (const char *)s->addr);

      if (s->elemSize != s->size)
        return snprintf(out, n, "%s[%u]+0x%x", s->name, off / s->elemSize, off % s->elemSize);
      return snprintf(out, n, "%s+0x%x", s->name, off);
    }
  /* a C file's World global (worldguard.h WORLD_BEGIN): dbghelp names no data, its place in the exe finds it */
  return snprintf(out, n, "the section+0x%x (reguildx+0x%lx)", (unsigned)(p - wg_Lo),
                  (unsigned long)(p - (const char *)GetModuleHandleA(0)));
}

/* the log's writing instructions seen (an open hash of their addresses) and the pages let through for the one
   instruction being stepped */
#define WG_SEEN 4096
static DWORD wg_Seen[WG_SEEN];
static char *wg_Open[8];
static int wg_NOpen;

static int wg_FirstTime(DWORD eip) {
  unsigned h = (eip * 2654435761u) % WG_SEEN;

  while (wg_Seen[h] != 0) {
    if (wg_Seen[h] == eip)
      return 0;
    h = (h + 1) % WG_SEEN;
  }
  wg_Seen[h] = eip;
  return 1;
}

static void wg_Log(const CONTEXT *ctx, const char *p) {
  char where[96], what[300], from[300];
  NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
  DWORD *fp = (DWORD *)ctx->Ebp;
  int k, n = 0;

  wg_SymInit();
  wg_Name(where, sizeof(where), p);
  wg_Code(what, sizeof(what), ctx->Eip);
  from[0] = 0;
  for (k = 0; k < 4 && (char *)fp > (char *)tib->StackLimit && (char *)(fp + 2) <= (char *)tib->StackBase; k++) {
    n += snprintf(from + n, sizeof(from) - n, " < ");
    n += wg_Code(from + n, sizeof(from) - n, fp[1]);
    if (n >= (int)sizeof(from) - 1 || (DWORD *)fp[0] <= fp)
      break;
    fp = (DWORD *)fp[0];
  }
  netsum_Trace("worldguard: write to %s at %s%s", where, what, from);
}

static LONG CALLBACK wg_Handler(EXCEPTION_POINTERS *e) {
  EXCEPTION_RECORD *r = e->ExceptionRecord;
  char *p, *page;
  char where[96];
  DWORD old;

  if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && wg_NOpen > 0) {
    while (wg_NOpen > 0) {
      page = wg_Open[--wg_NOpen];
      if (wg_Armed && wg_Depth == 0)
        VirtualProtect(page, 4096, PAGE_READONLY, &old);
    }
    return EXCEPTION_CONTINUE_EXECUTION;
  }
  if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->NumberParameters < 2 || r->ExceptionInformation[0] != 1)
    return EXCEPTION_CONTINUE_SEARCH;
  p = (char *)r->ExceptionInformation[1];
  if (!wg_Armed || p < wg_Lo || p >= wg_Lo + wg_Len)
    return EXCEPTION_CONTINUE_SEARCH;
  if (wg_Mode == 1) {
    wg_Name(where, sizeof(where), p);
    netsum_Trace("worldguard: write to %s at 0x%08lx outside the simulation", where, e->ContextRecord->Eip);
    return EXCEPTION_CONTINUE_SEARCH;
  }
  if (wg_FirstTime(e->ContextRecord->Eip))
    wg_Log(e->ContextRecord, p);
  page = (char *)((UINT_PTR)p & ~(UINT_PTR)4095);
  if (wg_NOpen == 8 || !VirtualProtect(page, 4096, PAGE_READWRITE, &old))
    return EXCEPTION_CONTINUE_SEARCH;
  wg_Open[wg_NOpen++] = page;
  e->ContextRecord->EFlags |= 0x100;
  return EXCEPTION_CONTINUE_EXECUTION;
}

void worldguard_Starts(void) {
  world_SetStarts();
  amt_WorldStarts();
  gs_WorldStarts();
  gv_WorldStarts();
}

void worldguard_Configure(const char *cmd) {
  const char *p;
  MEMORY_BASIC_INFORMATION mi;

  /* the last one given: netsim's and netreplay's default comes before the user's arguments */
  for (p = cmd; (p = strstr(p, "WORLDGUARD=")) != 0; p += strlen("WORLDGUARD="))
    wg_Mode = atoi(p + strlen("WORLDGUARD="));
  if (wg_Mode == 0)
    return;
  wg_Lo = worldguard_Begin;
  wg_Len = (SIZE_T)(((UINT_PTR)worldguard_End + 1 + 4095) & ~(UINT_PTR)4095) - (SIZE_T)wg_Lo;
  /* the image's pages of the section: those written since the start are a region of their own (copy on write) */
  if (((UINT_PTR)wg_Lo & 4095) != 0 || VirtualQuery(wg_Lo, &mi, sizeof(mi)) == 0 ||
      mi.AllocationBase != (void *)GetModuleHandleA(0)) {
    netsum_Trace("worldguard: the section at %p (%lu bytes) is not on pages of its own in the exe: off",
                 (void *)wg_Lo, (unsigned long)wg_Len);
    wg_Mode = 0;
    return;
  }
  AddVectoredExceptionHandler(1, wg_Handler);
  netsum_Trace("worldguard: mode %d, the section %p, %lu bytes", wg_Mode, (void *)wg_Lo, (unsigned long)wg_Len);
}
