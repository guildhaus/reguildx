/* The World's read-only face (docs/world.md, the fence): a C unit compiled with WORLD_READONLY, every unit but
   tools/worldfence.zig's writers, sees the World's globals const and names them by their read-only symbols,
   `<name>$ro`, which WORLD_RO_ALIAS defines at the storage's address. tools/worldfence.zig tells a unit's writable
   references from them. world.h declares its globals so; a World global of C's is declared so in its header:

     extern WORLD_RO unsigned tb_GameTicks WORLD_RO_SYMBOL(tb_GameTicks);

   and its defining file adds WORLD_RO_ALIAS(tb_GameTicks); after its definition. */
#ifndef WORLD_RO_H
#define WORLD_RO_H

#define WORLD_STR_(x) #x
#define WORLD_STR(x) WORLD_STR_(x)
#ifdef WORLD_READONLY
#define WORLD_RO const
#define WORLD_RO_SYMBOL(name) __asm__(WORLD_STR(__USER_LABEL_PREFIX__) #name "$ro")
#else
#define WORLD_RO
#define WORLD_RO_SYMBOL(name)
#endif
#define WORLD_RO_ALIAS(name)                                                                                       \
  extern __typeof__(name) name##_ro __asm__(WORLD_STR(__USER_LABEL_PREFIX__) #name "$ro")                         \
      __attribute__((alias(#name)))

#endif
