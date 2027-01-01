/* The port's crash record (src/crash.c, docs/testing.md): an unhandled exception in any thread writes
   crash\<date>_<time>[_p<player>]\ in the game's folder of its records (main.h main_OwnFile: the install's reguildx
   folder, whatever the working directory):

     reguildx.dmp   a minidump (dbghelp's MiniDumpWriteDump): every thread's stack and the memory they point to, the
                    exe's data segments; `zig build stacks -- <dump>` reads it with reguildx.pdb
     crash.txt      the exception, its module and offset, the exe, the game minute, the network game and player,
                    the build's hash, then the trace's last lines (netsum.h netsum_Trace)
     netsum-p<k>.log / .detail   a network game's last minutes (netsumfmt.h ns_RingDump), when it has them

   then tells the player in a Windows message box (not in a run started MINIMIZED, nor with NOCRASHBOX) and ends the
   process with the exception's code. The last CRASH_KEEP records are kept.

   Test hooks on the command line: CRASHTEST=<n> reads through a null pointer at the n-th game minute (from 1),
   CRASHSTACK=<n> overflows the stack there (tools/netsim.zig --crash-test, --crash-stack). */
#ifndef CRASH_H
#define CRASH_H

#define CRASH_KEEP 5
/* the exit code of a Zig panic or abort() */
#define CRASH_PANIC 0xE0000001u

/* reads the flags of the (upper-cased) command line and installs the handler */
void crash_Configure(const char *cmd);
/* installs the handler again, over one installed since (err.c err_Init's) */
void crash_Install(void);
/* a Zig panic's or abort's end (src/zig/root.zig, sim_c.zig, srv_c.zig): the message traced and an exception
   CRASH_PANIC raised, whose record has it */
void crash_Panic(const char *msg, unsigned int len);
/* a new game minute (cm.c, with netsum_Minute): the test hooks */
void crash_Minute(void);
/* every aligned word of the exe's writable sections that holds value, but those of [skip, skip + skipSize): hit
   gets the section's name and the word's offset in it. A debug check's (ch.c ch_MakeLocal): a player's build finds
   none */
void crash_FindWord(unsigned int value, const void *skip, unsigned int skipSize,
                    void (*hit)(const char *section, unsigned int offset));

#endif
