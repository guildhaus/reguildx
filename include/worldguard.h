/* The port's guard of the World (src/worldguard.c, docs/world.md): the World's globals lie in a section of their own
   (.world, world.h WORLD_STORAGE), which is read-only while a game runs outside the simulation's write points. A
   write there by anything else faults:

     WORLDGUARD=0   off, a release build's default
     WORLDGUARD=1   the write is traced ("worldguard: write to <global>[<index>]+<offset> ...") and the fault goes on
                    to the crash record (crash.h), whose dump has the writer's stack; a debug build's default, and
                    netsim's and netreplay's
     WORLDGUARD=2   the log: each writing instruction is traced once with its global, function, source line and
                    callers, and the write is let through; the run goes on

   The write points open it (worldguard_Open / worldguard_Close, nested): a frame's ticks and its turns' messages
   (sv.c sv_RunFrame), the game loop's own steps (main.c). Outside a game (the menus, a new game's setup, a load) it
   is open. A VirtualProtect of the section that fails ends the game (crash.h crash_Panic, "environment: worldguard:
   VirtualProtect failed with error <n> ..."): the machine's failure, not the game's. */
#ifndef WORLDGUARD_H
#define WORLDGUARD_H

/* a guarded global: its name, address, size and the size of its table's element (its own size for a record) */
typedef struct WORLDGUARDSYM {
  const char *name;
  void *addr;
  unsigned size;
  unsigned elemSize;
} WORLDGUARDSYM;

/* a C file's World globals are defined between WORLD_BEGIN and WORLD_END, without an initial value: the pragma puts
   only zero-started (bss) ones into the section, one with a value would land in .data unguarded. A start that is not
   zero is set by the file's <prefix>_WorldStarts, which world_SetStarts' caller runs next (worldguard_Starts): a
   constructor would not do, the optimizer folds its stores into an initial value */
#define WORLD_BEGIN _Pragma("clang section bss = \".world$m\"")
#define WORLD_END _Pragma("clang section bss = \"\"")
void worldguard_Starts(void);
void amt_WorldStarts(void);
void gs_WorldStarts(void);
void gv_WorldStarts(void);
/* the World's starts that are not zero (src/zig/sim/sim_c.zig): first thing at the program's start */
void world_SetStarts(void);
/* reads WORLDGUARD=<mode> of the (upper-cased) command line, the last one given, and installs the handler */
void worldguard_Configure(const char *cmd);
/* the game runs (main.c main_GameLoop's rounds): the guard closes outside the write points; and ends */
void worldguard_Arm(void);
void worldguard_Disarm(void);
/* a write point's begin and end */
void worldguard_Open(void);
void worldguard_Close(void);
/* 1 inside a write point, armed or not: the simulation's code runs (a frame's own code inside one is not in it) */
int worldguard_AtWritePoint(void);
/* a frame drawn inside a write point (sv.c sv_RunFrame: the game loop's steps wait in frames) closes it for the
   frame's own code: the write points' depth before, which Resume puts back */
int worldguard_Suspend(void);
void worldguard_Resume(int depth);
/* a new game minute (cm.c cm_ExTime): the guard's cost traced now and then */
void worldguard_Minute(void);

#endif
