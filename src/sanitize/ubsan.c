/* The -Dsanitize build's UBSan runtime (docs/testing.md). The game's C is compiled with -fsanitize-recover, so a
   check that fails calls the handler and the game goes on: one run lists every check that failed, not only the first
   (zig's own runtime panics at the first). Each check site is written once to ubsan-<process id>.log in the working
   directory, with the frames that reached it named by dbghelp from the exe's PDB. This unit itself is compiled
   without the sanitizer. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <dbghelp.h>

typedef struct {
  const char *file;
  unsigned int line, col;
} UBLOC;

typedef struct {
  unsigned short kind, info; /* kind 0: an integer, info bit 0 signed, info >> 1 its bit width */
  char name[1];
} UBTYPE;

typedef BOOL(WINAPI *UBSYMINIT)(HANDLE, PCSTR, BOOL);
typedef DWORD(WINAPI *UBSYMOPTS)(DWORD);
typedef BOOL(WINAPI *UBSYMFROMADDR)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
typedef BOOL(WINAPI *UBSYMLINE)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);

#define UB_SITES 8192 /* a power of two */
#define UB_FRAMES 8

static volatile LONG ub_Lock;
static const void *ub_Sites[UB_SITES];
static int ub_NSites;
static FILE *ub_File;
static int ub_SymState; /* 0 not tried, 1 ready, -1 failed */
static UBSYMFROMADDR ub_SymFromAddr;
static UBSYMLINE ub_SymLine;

static void ub_Acquire(void) {
  while (InterlockedCompareExchange(&ub_Lock, 1, 0) != 0)
    Sleep(0);
}

static void ub_Release(void) { InterlockedExchange(&ub_Lock, 0); }

/* 1 the first time a site is seen; a full table drops the rest */
static int ub_FirstAt(const void *site) {
  unsigned int k = ((unsigned int)(UINT_PTR)site >> 2) & (UB_SITES - 1);

  if (ub_NSites >= UB_SITES / 2)
    return 0;
  while (ub_Sites[k] != 0) {
    if (ub_Sites[k] == site)
      return 0;
    k = (k + 1) & (UB_SITES - 1);
  }
  ub_Sites[k] = site;
  ub_NSites++;
  return 1;
}

static void ub_InitSymbols(void) {
  char dir[MAX_PATH], path[2 * MAX_PATH + 16];
  char *slash;
  HMODULE h;
  UBSYMINIT init;
  UBSYMOPTS opts;

  ub_SymState = -1;
  if ((h = LoadLibraryA("dbghelp.dll")) == 0)
    return;
  init = (UBSYMINIT)(void *)GetProcAddress(h, "SymInitialize");
  opts = (UBSYMOPTS)(void *)GetProcAddress(h, "SymSetOptions");
  ub_SymFromAddr = (UBSYMFROMADDR)(void *)GetProcAddress(h, "SymFromAddr");
  ub_SymLine = (UBSYMLINE)(void *)GetProcAddress(h, "SymGetLineFromAddr64");
  if (init == 0 || opts == 0 || ub_SymFromAddr == 0 || ub_SymLine == 0)
    return;
  opts(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
  /* the exe names its PDB without a folder: beside it, or zig-out/bin's for the exe staged in zig-out/run */
  GetModuleFileNameA(0, dir, MAX_PATH);
  if ((slash = strrchr(dir, '\\')) != 0)
    *slash = 0;
  sprintf(path, "%s;%s\\..\\bin", dir, dir);
  if (init(GetCurrentProcess(), path, TRUE))
    ub_SymState = 1;
}

static void ub_WriteFrame(UINT_PTR addr) {
  char buf[sizeof(SYMBOL_INFO) + 256];
  SYMBOL_INFO *sym = (SYMBOL_INFO *)buf;
  IMAGEHLP_LINE64 line;
  DWORD64 off = 0;
  DWORD lineOff = 0;

  fprintf(ub_File, "    reguildx+0x%x", (unsigned int)(addr - (UINT_PTR)GetModuleHandleA(0)));
  if (ub_SymState == 1) {
    memset(buf, 0, sizeof(buf));
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;
    /* a return address: its call is the byte before */
    if (ub_SymFromAddr(GetCurrentProcess(), addr - 1, &off, sym))
      fprintf(ub_File, " %s", sym->Name);
    memset(&line, 0, sizeof(line));
    line.SizeOfStruct = sizeof(line);
    if (ub_SymLine(GetCurrentProcess(), addr - 1, &lineOff, &line))
      fprintf(ub_File, " %s:%lu", line.FileName, line.LineNumber);
  }
  fputc('\n', ub_File);
}

static int ub_InExe(const void *addr) {
  HMODULE exe = GetModuleHandleA(0), m = 0;

  return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)addr, &m) &&
         m == exe;
}

/* the failed check's line, then the frames from the checking function up (the EBP chain: every C function of the
   game keeps its frame pointer) */
static void ub_Report(const UBLOC *loc, void **fp, const char *fmt, ...) {
  NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
  char path[64];
  va_list ap;
  int i;

  ub_Acquire();
  if (!ub_FirstAt(loc)) {
    ub_Release();
    return;
  }
  if (ub_File == 0) {
    sprintf(path, "ubsan-%lu.log", GetCurrentProcessId());
    ub_File = fopen(path, "w");
  }
  if (ub_File != 0) {
    if (ub_SymState == 0)
      ub_InitSymbols();
    fprintf(ub_File, "%s:%u:%u: ", loc->file != 0 ? loc->file : "?", loc->line, loc->col);
    va_start(ap, fmt);
    vfprintf(ub_File, fmt, ap);
    va_end(ap);
    fputc('\n', ub_File);
    for (i = 0; i < UB_FRAMES && fp != 0; i++) {
      if ((void *)fp < tib->StackLimit || (void *)(fp + 2) > tib->StackBase || !ub_InExe(fp[1]))
        break;
      ub_WriteFrame((UINT_PTR)fp[1]);
      if ((void **)fp[0] <= fp)
        break;
      fp = (void **)fp[0];
    }
    fflush(ub_File);
  }
  ub_Release();
}

#define UB_FP ((void **)__builtin_frame_address(0))

static const char *ub_Name(const UBTYPE *t) { return t != 0 ? t->name : "?"; }

/* an integer operand as a number: a value up to the pointer's width is the handle itself */
static long long ub_Int(const UBTYPE *t, void *v) {
  unsigned int bits = t != 0 && t->kind == 0 ? 1u << (t->info >> 1) : 32;
  int sign = t != 0 && t->kind == 0 && (t->info & 1);

  if (bits > 32)
    return bits == 64 ? *(long long *)v : 0;
  if (sign)
    return bits == 32 ? (long long)(int)(INT_PTR)v : bits == 16 ? (short)(INT_PTR)v : (signed char)(INT_PTR)v;
  return (long long)(unsigned int)(UINT_PTR)v;
}

typedef struct {
  UBLOC loc;
  const UBTYPE *type;
} UBOVERFLOW;

static void ub_Overflow(UBOVERFLOW *d, void *a, void *b, const char *op, void **fp) {
  ub_Report(&d->loc, fp, "overflow: %lld %s %lld in %s", ub_Int(d->type, a), op, ub_Int(d->type, b),
            ub_Name(d->type));
}

void __ubsan_handle_add_overflow(UBOVERFLOW *d, void *a, void *b) { ub_Overflow(d, a, b, "+", UB_FP); }
void __ubsan_handle_sub_overflow(UBOVERFLOW *d, void *a, void *b) { ub_Overflow(d, a, b, "-", UB_FP); }
void __ubsan_handle_mul_overflow(UBOVERFLOW *d, void *a, void *b) { ub_Overflow(d, a, b, "*", UB_FP); }

void __ubsan_handle_negate_overflow(UBOVERFLOW *d, void *a) {
  ub_Report(&d->loc, UB_FP, "overflow: -(%lld) in %s", ub_Int(d->type, a), ub_Name(d->type));
}

void __ubsan_handle_divrem_overflow(UBOVERFLOW *d, void *a, void *b) {
  ub_Report(&d->loc, UB_FP, "division: %lld / %lld in %s", ub_Int(d->type, a), ub_Int(d->type, b),
            ub_Name(d->type));
}

typedef struct {
  UBLOC loc;
  const UBTYPE *lhs, *rhs;
} UBSHIFT;

void __ubsan_handle_shift_out_of_bounds(UBSHIFT *d, void *a, void *b) {
  ub_Report(&d->loc, UB_FP, "shift: %lld (%s) by %lld (%s)", ub_Int(d->lhs, a), ub_Name(d->lhs), ub_Int(d->rhs, b),
            ub_Name(d->rhs));
}

typedef struct {
  UBLOC loc;
  const UBTYPE *array, *index;
} UBBOUNDS;

void __ubsan_handle_out_of_bounds(UBBOUNDS *d, void *i) {
  ub_Report(&d->loc, UB_FP, "index %lld out of bounds of %s", ub_Int(d->index, i), ub_Name(d->array));
}

typedef struct {
  UBLOC loc;
  const UBTYPE *type;
  unsigned char logAlign, kind;
} UBMISMATCH;

void __ubsan_handle_type_mismatch_v1(UBMISMATCH *d, void *p) {
  static const char *const kinds[] = {"load of", "store to", "reference to", "member access within"};

  /* with null a valid address (-fno-delete-null-pointer-checks) the object size check fails every offset taken
     from a null pointer (AI_FIELD's offsetof); a load through null ends in the crash record anyway */
  if (p == 0)
    return;
  ub_Report(&d->loc, UB_FP, "%s %s %p (alignment %u, or too small an object)",
            d->kind < 4 ? kinds[d->kind] : "use of", ub_Name(d->type), p, 1u << d->logAlign);
}

typedef struct {
  UBLOC loc;
} UBPLAIN;

void __ubsan_handle_pointer_overflow(UBPLAIN *d, void *base, void *result) {
  ub_Report(&d->loc, UB_FP, "pointer overflow: %p to %p", base, result);
}

void __ubsan_handle_load_invalid_value(UBOVERFLOW *d, void *v) {
  ub_Report(&d->loc, UB_FP, "invalid value %lld of %s", ub_Int(d->type, v), ub_Name(d->type));
}

typedef struct {
  UBLOC loc;
  const UBTYPE *from, *to;
} UBFLOATCAST;

void __ubsan_handle_float_cast_overflow(UBFLOATCAST *d, void *v) {
  (void)v;
  ub_Report(&d->loc, UB_FP, "%s out of the range of %s", ub_Name(d->from), ub_Name(d->to));
}

typedef struct {
  UBLOC loc;
  const UBTYPE *type;
} UBVLA;

void __ubsan_handle_vla_bound_not_positive(UBVLA *d, void *v) {
  ub_Report(&d->loc, UB_FP, "variable length array bound %lld", ub_Int(d->type, v));
}

typedef struct {
  UBLOC loc, attr;
  int arg;
} UBNONNULLARG;

void __ubsan_handle_nonnull_arg(UBNONNULLARG *d) {
  ub_Report(&d->loc, UB_FP, "null passed as argument %d, declared nonnull", d->arg);
}

void __ubsan_handle_nonnull_return_v1(UBPLAIN *d, UBLOC *where) {
  ub_Report(where, UB_FP, "null returned from a function declared nonnull (%s:%u)", d->loc.file, d->loc.line);
}

typedef struct {
  UBLOC loc;
  unsigned char kind;
} UBBUILTIN;

void __ubsan_handle_invalid_builtin(UBBUILTIN *d) {
  ub_Report(&d->loc, UB_FP, "%s", d->kind == 0 ? "ctz of 0" : d->kind == 1 ? "clz of 0" : "invalid builtin use");
}

typedef struct {
  UBLOC loc, assumption;
  const UBTYPE *type;
} UBALIGNASSUME;

void __ubsan_handle_alignment_assumption(UBALIGNASSUME *d, void *p, void *align, void *offset) {
  (void)offset;
  ub_Report(&d->loc, UB_FP, "%p assumed aligned to %u", p, (unsigned int)(UINT_PTR)align);
}

/* the code after it is gone: no going on */
void __ubsan_handle_builtin_unreachable(UBPLAIN *d) {
  ub_Report(&d->loc, UB_FP, "__builtin_unreachable reached");
  __builtin_trap();
}

void __ubsan_handle_missing_return(UBPLAIN *d) {
  ub_Report(&d->loc, UB_FP, "the end of a function that returns a value reached");
  __builtin_trap();
}
