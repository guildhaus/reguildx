/* The port's crash record: include/crash.h. The handler only starts a writer thread and waits for it: after a stack
   overflow the crashed thread has a page of stack left, and dbghelp wants the dumping thread to be another one.
   Everything the writer needs is static or resolved at the start, so that it allocates nothing itself; only the
   netsum ring's part (the last) goes through the C runtime. The box comes from a thread of its own, which the
   handler starts after the writer: MessageBox wants a stack too. */
#include "sdl3_time.h"
#include "sdl3_thread.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <dbghelp.h>
#include "ai_types.h"
#include "ai.h"
#include "f3gm.h" /* ai_GameFlags */
#include "main.h" /* main_Window, main_Minimized, main_OwnFile */
#include "ver.h"
#include "netsum.h"
#include "netsumfmt.h"
#include "crash.h"

/* the kernel's: sdl3_thread.h's (through main.h) allocates, and its handle is no thread's */
#undef CreateThread

extern unsigned short ai_PlayerId;

/* MiniDumpWriteDump, resolved at the start: no LoadLibrary in a crashed process, whose loader lock may be held */
typedef BOOL(WINAPI *CRASHDUMPFN)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                  PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
/* the stacks, the memory they point to and the exe's globals (the game's state) without the heap: the full memory
   is some 650 MB */
#define CRASH_DUMP_TYPE                                                                                              \
  (MiniDumpWithDataSegs | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo |                          \
   MiniDumpWithUnloadedModules)
#define CRASH_WRITE_MS 60000

static CRASHDUMPFN crash_DumpFn;
static volatile LONG crash_Entered;
static EXCEPTION_POINTERS *crash_Ep;
static DWORD crash_ThreadId, crash_WriterId;
static char crash_PanicMsg[512];
static int crash_NoBox;
static int crash_TestMinute, crash_StackMinute, crash_Minutes;
/* the records' folder (main_OwnFile), resolved at the start as the rest the writer needs */
static char crash_Base[MAX_PATH] = "crash";
static char crash_Dir[MAX_PATH + 32];
static char crash_Text[0x1000];
static char crash_Tail[0x10000];

static void crash_Put(HANDLE f, const char *s, DWORD n) {
  DWORD w;

  WriteFile(f, s, n, &w, NULL);
}

static const char *crash_Name(DWORD code) {
  switch (code) {
  case EXCEPTION_ACCESS_VIOLATION:
    return "access violation";
  case EXCEPTION_STACK_OVERFLOW:
    return "stack overflow";
  case EXCEPTION_INT_DIVIDE_BY_ZERO:
    return "integer division by zero";
  case EXCEPTION_ILLEGAL_INSTRUCTION:
    return "illegal instruction";
  case EXCEPTION_IN_PAGE_ERROR:
    return "in-page error";
  case EXCEPTION_BREAKPOINT:
    return "breakpoint";
  case 0xC0000409:
    return "stack buffer overrun / fail fast";
  case CRASH_PANIC:
    return "panic";
  }
  return "exception";
}

/* the oldest records beyond CRASH_KEEP, files and folder (the names sort by their date and time) */
static void crash_Prune(void) {
  static char names[64][MAX_PATH];
  static char path[MAX_PATH * 2];
  WIN32_FIND_DATAA fd;
  HANDLE h;
  int n = 0, i, j, oldest;

  sprintf(path, "%s\\*", crash_Base);
  h = FindFirstFileA(path, &fd);
  if (h == INVALID_HANDLE_VALUE)
    return;
  do {
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' && n < 64)
      strcpy(names[n++], fd.cFileName);
  } while (FindNextFileA(h, &fd));
  FindClose(h);
  while (n > CRASH_KEEP) {
    oldest = 0;
    for (i = 1; i < n; i++)
      if (strcmp(names[i], names[oldest]) < 0)
        oldest = i;
    sprintf(path, "%s\\%s\\*", crash_Base, names[oldest]);
    h = FindFirstFileA(path, &fd);
    if (h != INVALID_HANDLE_VALUE) {
      do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
          sprintf(path, "%s\\%s\\%s", crash_Base, names[oldest], fd.cFileName);
          DeleteFileA(path);
        }
      } while (FindNextFileA(h, &fd));
      FindClose(h);
    }
    sprintf(path, "%s\\%s", crash_Base, names[oldest]);
    RemoveDirectoryA(path);
    for (j = oldest; j < n - 1; j++)
      strcpy(names[j], names[j + 1]);
    n--;
  }
}

/* crash.txt: what the dump does not say at a glance */
static void crash_WriteText(const char *path, const SYSTEMTIME *t, int dumped) {
  EXCEPTION_RECORD *er = crash_Ep->ExceptionRecord;
  char module[MAX_PATH] = "?", exe[MAX_PATH] = "?";
  HMODULE mod = 0, base = GetModuleHandleA(NULL);
  IMAGE_NT_HEADERS *exe_head = (IMAGE_NT_HEADERS *)((char *)base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  HANDLE f;
  unsigned long long build = 0, data = 0;
  int n = 0, network = (ai_GameFlags & GAME_NETWORK) != 0;
  unsigned int tail;

  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         (LPCSTR)er->ExceptionAddress, &mod))
    GetModuleFileNameA(mod, module, sizeof(module));
  GetModuleFileNameA(NULL, exe, sizeof(exe));
  n += sprintf(crash_Text + n, "reguildx crash record\n");
  n += sprintf(crash_Text + n, "written: %04d-%02d-%02d %02d:%02d:%02d\n", t->wYear, t->wMonth, t->wDay, t->wHour,
               t->wMinute, t->wSecond);
  n += sprintf(crash_Text + n, "exception: 0x%08lX %s at 0x%p, thread %lu\n", er->ExceptionCode,
               crash_Name(er->ExceptionCode), er->ExceptionAddress, crash_ThreadId);
  if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
    n += sprintf(crash_Text + n, "access: %s 0x%08lX\n",
                 er->ExceptionInformation[0] == 0 ? "read of" : er->ExceptionInformation[0] == 8 ? "execution at"
                                                                                                : "write to",
                 (unsigned long)er->ExceptionInformation[1]);
  if (er->ExceptionCode == CRASH_PANIC && crash_PanicMsg[0] != 0)
    n += sprintf(crash_Text + n, "panic: %s\n", crash_PanicMsg);
  n += sprintf(crash_Text + n, "module: %s +0x%lX\n", module,
               mod != 0 ? (unsigned long)((char *)er->ExceptionAddress - (char *)mod) : 0ul);
  /* the PE header's link time tells builds apart where the hashes are not there (a single player game's) */
  n += sprintf(crash_Text + n, "exe: %s, linked 0x%08lX\n", exe, (unsigned long)exe_head->FileHeader.TimeDateStamp);
  if (ver_Cached(&build, &data))
    n += sprintf(crash_Text + n, "build: %016llx, game data: %016llx\n", build, data);
  n += sprintf(crash_Text + n, "game minute: year %d %02u:%02d\n", ai_Clock.year, ai_Clock.hour,
               ai_Clock.min);
  if (network)
    n += sprintf(crash_Text + n, "network game: player %d of %d, character %d\n", ai_NetPlayer, ai_NumPlayers,
                 ai_PlayerId);
  else
    n += sprintf(crash_Text + n, "single player\n");
  n += sprintf(crash_Text + n, "dump: %s\n", dumped ? "reguildx.dmp" : "none (dbghelp failed)");
  n += sprintf(crash_Text + n, "\nthe trace's last lines:\n");
  f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE)
    return;
  crash_Put(f, crash_Text, n);
  tail = netsum_TraceTailCopy(crash_Tail, sizeof(crash_Tail));
  crash_Put(f, crash_Tail, tail);
  CloseHandle(f);
}

/* the data segments of the exe only: the system's and the graphics driver's DLLs have some of their own that
   double the dump and say nothing about the game */
static BOOL CALLBACK crash_DumpModule(PVOID exe, const PMINIDUMP_CALLBACK_INPUT in, PMINIDUMP_CALLBACK_OUTPUT out) {
  if (in->CallbackType == ModuleCallback && in->Module.BaseOfImage != (ULONG64)(ULONG_PTR)exe)
    out->ModuleWriteFlags &= ~ModuleWriteDataSeg;
  return TRUE;
}

static DWORD WINAPI crash_Writer(LPVOID unused) {
  static char path[MAX_PATH * 2], detail[MAX_PATH * 2];
  MINIDUMP_EXCEPTION_INFORMATION info;
  MINIDUMP_CALLBACK_INFORMATION cb;
  SYSTEMTIME t;
  HANDLE f;
  int dumped = 0, network = (ai_GameFlags & GAME_NETWORK) != 0;

  (void)unused;
  GetLocalTime(&t);
  CreateDirectoryA(crash_Base, NULL);
  if (network)
    sprintf(crash_Dir, "%s\\%04d-%02d-%02d_%02d-%02d-%02d_p%d", crash_Base, t.wYear, t.wMonth, t.wDay, t.wHour,
            t.wMinute, t.wSecond, ai_NetPlayer);
  else
    sprintf(crash_Dir, "%s\\%04d-%02d-%02d_%02d-%02d-%02d", crash_Base, t.wYear, t.wMonth, t.wDay, t.wHour,
            t.wMinute, t.wSecond);
  CreateDirectoryA(crash_Dir, NULL);
  sprintf(path, "%s\\reguildx.dmp", crash_Dir);
  f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (f != INVALID_HANDLE_VALUE && crash_DumpFn != 0) {
    info.ThreadId = crash_ThreadId;
    info.ExceptionPointers = crash_Ep;
    info.ClientPointers = FALSE;
    cb.CallbackRoutine = crash_DumpModule;
    cb.CallbackParam = GetModuleHandleA(NULL);
    dumped = crash_DumpFn(GetCurrentProcess(), GetCurrentProcessId(), f, CRASH_DUMP_TYPE, &info, NULL, &cb);
  }
  if (f != INVALID_HANDLE_VALUE)
    CloseHandle(f);
  sprintf(path, "%s\\crash.txt", crash_Dir);
  crash_WriteText(path, &t, dumped);
  crash_Prune();
  if (network) {
    sprintf(path, "%s\\netsum-p%d.log", crash_Dir, ai_NetPlayer);
    sprintf(detail, "%s\\netsum-p%d.detail", crash_Dir, ai_NetPlayer);
    ns_RingDump(netsum_Head(), path, detail);
  }
  return 0;
}

static DWORD WINAPI crash_Box(LPVOID unused) {
  static char path[MAX_PATH * 2];
  static wchar_t wpath[MAX_PATH * 2], box[MAX_PATH * 3];

  (void)unused;
  GetFullPathNameA(crash_Dir, sizeof(path), path, NULL);
  MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH * 2);
  /* wide: the umlauts whatever the system's code page */
  wcscpy(box, L"Die Gilde (reguildx) ist abgest\u00fcrzt.\n\nEin Absturzbericht liegt im Ordner\n\n");
  wcscat(box, wpath);
  wcscat(box, L"\n\nBitte schicke diesen Ordner als Zip-Datei mit einer kurzen Beschreibung, was gerade "
              L"geschah, an die Entwickler von reguildx. Danke!");
  /* a full screen game would cover the box; async, as the window's thread is the crashed one or waits for it */
  if (main_Window != 0)
    ShowWindowAsync(main_Window, SW_MINIMIZE);
  MessageBoxW(NULL, box, L"reguildx: Absturz", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
  return 0;
}

static LONG WINAPI crash_Filter(EXCEPTION_POINTERS *ep) {
  HANDLE th;

  if (InterlockedExchange(&crash_Entered, 1) != 0) {
    /* the writer's own crash ends the process with the first one's code; another thread's waits for the writer,
       which ends it */
    if (GetCurrentThreadId() == crash_WriterId)
      TerminateProcess(GetCurrentProcess(), crash_Ep->ExceptionRecord->ExceptionCode);
    Sleep(INFINITE);
  }
  crash_Ep = ep;
  crash_ThreadId = GetCurrentThreadId();
  th = CreateThread(NULL, 0x40000, crash_Writer, NULL, 0, &crash_WriterId);
  if (th != NULL) {
    /* the netsum ring's part goes through the C runtime, whose locks the crashed thread may hold: the box comes
       after a while all the same */
    WaitForSingleObject(th, CRASH_WRITE_MS);
    CloseHandle(th);
  }
  if (!crash_NoBox && (th = CreateThread(NULL, 0x40000, crash_Box, NULL, 0, NULL)) != NULL) {
    WaitForSingleObject(th, INFINITE);
    CloseHandle(th);
  }
  TerminateProcess(GetCurrentProcess(), ep->ExceptionRecord->ExceptionCode);
  return EXCEPTION_EXECUTE_HANDLER;
}

void crash_Panic(const char *msg, unsigned int len) {
  ULONG_PTR arg[1];

  if (len >= sizeof(crash_PanicMsg))
    len = sizeof(crash_PanicMsg) - 1;
  memcpy(crash_PanicMsg, msg, len);
  crash_PanicMsg[len] = 0;
  netsum_Trace("crash: %s", crash_PanicMsg);
  arg[0] = (ULONG_PTR)crash_PanicMsg;
  RaiseException(CRASH_PANIC, EXCEPTION_NONCONTINUABLE, 1, arg);
  TerminateProcess(GetCurrentProcess(), CRASH_PANIC);
}

/* the C runtime's abort (an assert's): its own end is exit code 3, without the filter */
static void crash_Abort(int sig) {
  (void)sig;
  crash_Panic("abort()", 7);
}

void crash_Install(void) {
  /* over err.c's err_ExceptionFilter (0x4215c0): its _crashdump.log names frames by the original's symbol map
     (<exe>.dbg), which reguildx has none of */
  SetUnhandledExceptionFilter(crash_Filter);
}

void crash_Configure(const char *cmd) {
  const char *p;
  HMODULE dbghelp;

  if ((p = strstr(cmd, "CRASHTEST=")) != 0)
    crash_TestMinute = atoi(p + strlen("CRASHTEST="));
  if ((p = strstr(cmd, "CRASHSTACK=")) != 0)
    crash_StackMinute = atoi(p + strlen("CRASHSTACK="));
  crash_NoBox = strstr(cmd, "NOCRASHBOX") != 0 || main_Minimized != 0;
  main_OwnFile(crash_Base, sizeof(crash_Base), "crash");
  dbghelp = LoadLibraryA("dbghelp.dll");
  if (dbghelp != 0)
    crash_DumpFn = (CRASHDUMPFN)GetProcAddress(dbghelp, "MiniDumpWriteDump");
  signal(SIGABRT, crash_Abort);
  crash_Install();
}

/* CRASHTEST's: a read through a null pointer the compiler cannot see through */
static int crash_TestNull(void) {
  volatile int *volatile p = 0;

  netsum_Trace("crash test: reads through a null pointer (year %d %02u:%02d)", ai_Clock.year, ai_Clock.hour,
               ai_Clock.min);
  return *p;
}

/* CRASHSTACK's: an unbounded recursion, each call holding a page the optimiser cannot drop */
static int crash_TestRecurse(volatile int depth) {
  volatile char page[4096];

  /* never true, but the compiler cannot know that of a volatile */
  if (depth < 0)
    return 0;
  page[0] = (char)depth;
  page[sizeof(page) - 1] = (char)(depth + 1);
  return crash_TestRecurse(depth + 1) + page[0] + page[sizeof(page) - 1];
}

void crash_Minute(void) {
  crash_Minutes++;
  if (crash_Minutes == crash_TestMinute)
    crash_TestNull();
  if (crash_Minutes == crash_StackMinute) {
    netsum_Trace("crash test: overflows the stack (year %d %02u:%02d)", ai_Clock.year, ai_Clock.hour,
                 ai_Clock.min);
    crash_TestRecurse(0);
  }
}

void crash_FindWord(unsigned int value, const void *skip, unsigned int skipSize,
                    void (*hit)(const char *section, unsigned int offset)) {
#ifdef NDEBUG
  (void)value, (void)skip, (void)skipSize, (void)hit;
#else
  char *base = (char *)GetModuleHandleA(NULL);
  IMAGE_NT_HEADERS *head = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(head);
  char name[IMAGE_SIZEOF_SHORT_NAME + 1];
  const unsigned int *w, *end;
  int i;

  for (i = 0; i < head->FileHeader.NumberOfSections; i++, sec++) {
    if (!(sec->Characteristics & IMAGE_SCN_MEM_WRITE))
      continue;
    memcpy(name, sec->Name, IMAGE_SIZEOF_SHORT_NAME);
    name[IMAGE_SIZEOF_SHORT_NAME] = 0;
    w = (const unsigned int *)(base + sec->VirtualAddress);
    end = w + sec->Misc.VirtualSize / 4;
    for (; w < end; w++)
      if (*w == value && ((const char *)w < (const char *)skip || (const char *)w >= (const char *)skip + skipSize))
        hit(name, (unsigned int)((const char *)w - (base + sec->VirtualAddress)));
  }
#endif
}
