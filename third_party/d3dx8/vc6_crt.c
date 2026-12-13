/* vc6_crt.c -- the Visual C++ 6 runtime pieces that the DirectX 8.1 SDK's d3dx8.lib (built with VC6, for its static
   CRT) needs and mingw-w64's CRT has not. GildeGold_TL.exe links d3dx8.lib (build.zig); the rest of what the library
   calls (malloc, sprintf, the Win32 imports ...) mingw-w64 has under the same names. */
#include <stdlib.h>

/* set by the compiler in any object that uses floating point; the CRT checks nothing of it here */
int _fltused = 0x9875;

/* C++ operator new / delete (d3dx8.lib's objects call them by their MSVC names, aliased below) */
__attribute__((used)) void *__cdecl vc6_new(unsigned int size) { return malloc(size ? size : 1); }
__attribute__((used)) void __cdecl vc6_delete(void *p) { free(p); }

/* `eh vector constructor iterator' / `eh vector destructor iterator': construct or destroy count objects of size
   bytes at p (the destructor in reverse order). VC6's also destroy what was built when a constructor throws;
   d3dx8.lib's constructors do not throw. */
typedef void(__thiscall *vc6_xtor)(void *);

__attribute__((used)) void __stdcall vc6_vector_ctor(void *p, unsigned int size, int count, vc6_xtor ctor, vc6_xtor dtor) {
  (void)dtor;
  for (int i = 0; i < count; i++)
    ctor((char *)p + (size_t)i * size);
}

__attribute__((used)) void __stdcall vc6_vector_dtor(void *p, unsigned int size, int count, vc6_xtor dtor) {
  for (int i = count - 1; i >= 0; i--)
    dtor((char *)p + (size_t)i * size);
}

__asm__(".intel_syntax noprefix\n"
        /* the MSVC names: jumps keep the arguments and the callee's own stack cleanup */
        ".globl \"??2@YAPAXI@Z\"\n"
        "\"??2@YAPAXI@Z\": jmp _vc6_new\n"
        ".globl \"??3@YAXPAX@Z\"\n"
        "\"??3@YAXPAX@Z\": jmp _vc6_delete\n"
        ".globl \"??_L@YGXPAXIHP6EX0@Z1@Z\"\n"
        "\"??_L@YGXPAXIHP6EX0@Z1@Z\": jmp _vc6_vector_ctor@20\n"
        ".globl \"??_M@YGXPAXIHP6EX0@Z@Z\"\n"
        "\"??_M@YGXPAXIHP6EX0@Z@Z\": jmp _vc6_vector_dtor@16\n"

        /* the SEH chain's head is fs:[__except_list]: the symbol is the absolute offset 0 */
        ".globl __except_list\n"
        ".set __except_list, 0\n"

        /* edx:eax >> cl, unsigned */
        ".globl __aullshr\n"
        "__aullshr:\n"
        "  cmp cl, 64\n"
        "  jae 2f\n"
        "  cmp cl, 32\n"
        "  jae 1f\n"
        "  shrd eax, edx, cl\n"
        "  shr edx, cl\n"
        "  ret\n"
        "1:\n"
        "  mov eax, edx\n"
        "  xor edx, edx\n"
        "  and cl, 31\n"
        "  shr eax, cl\n"
        "  ret\n"
        "2:\n"
        "  xor eax, eax\n"
        "  xor edx, edx\n"
        "  ret\n"

        /* the stack probe: eax bytes are taken from the stack, each page touched in order (the guard page) */
        ".globl __alloca_probe\n"
        "__alloca_probe:\n"
        "  push ecx\n"
        "  lea ecx, [esp + 4]\n" /* the return address' slot: it moves down with the stack, and ret pops it */
        "  sub ecx, eax\n"
        "  sbb eax, eax\n"
        "  not eax\n"
        "  and ecx, eax\n"
        "  mov eax, esp\n"
        "  and eax, -4096\n"
        "3:\n"
        "  cmp ecx, eax\n"
        "  jb 4f\n"
        "  mov eax, ecx\n"
        "  pop ecx\n"
        "  xchg esp, eax\n"
        "  mov eax, [eax]\n"
        "  mov [esp], eax\n"
        "  ret\n"
        "4:\n"
        "  sub eax, 4096\n"
        "  test [eax], eax\n"
        "  jmp 3b\n"
        ".att_syntax prefix\n");
