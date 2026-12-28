/* The port's version check (src/zig/ver.zig, docs/network.md): hashes of this game's build (its exe's
   bytes) and of the game data its simulation reads (ver.zig names the files). Every game's hello carries them; the
   session refuses a game whose hashes differ from the host's, since the two would compute apart. */
#ifndef VERCHECK_H
#define VERCHECK_H

/* this game's hashes, computed at the first call */
void ver_Get(unsigned long long *build, unsigned long long *data);
/* the same if ver_Get computed them already (a network game's hello), else 0: reads no file (the crash record's) */
int ver_Cached(unsigned long long *build, unsigned long long *data);

#endif
