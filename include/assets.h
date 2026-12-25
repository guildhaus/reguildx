/* The port's patched archives (src/zig/assets_c.zig): where reguildx.exe runs from the install, it makes them
   itself from the install's archives and the patches built into it (assets/), into its own Resources folder. */
#ifndef ASSETS_H
#define ASSETS_H

/* the patches applied to the archives of the install's Resources base, into root (both end in a separator): 1 when
   done, 0 with the reason in msg (msg_len bytes) when not, and the game runs with the install's archives */
int assets_Write(const char *root, const char *base, char *msg, int msg_len);

#endif
