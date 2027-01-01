/* The port's check of the Derived caches (docs/world.md, src/cachecheck.c): with CACHECHECK on the command line, each
   game minute recomputes them from the World beside the live ones; the first difference is traced ("cachecheck: ...")
   and ends the game through the crash record (crash.h). Off unless given; tools/netsim.zig gives it. */
#ifndef CACHECHECK_H
#define CACHECHECK_H

/* reads CACHECHECK of the (upper-cased) command line */
void cachecheck_Configure(const char *cmd);
/* a new game minute (cm.c cm_ExTime, after the wind's update): the checks, when on */
void cachecheck_Minute(void);
/* the town's walk map was built and its ground saved (ch.c ch_SaveTownGround): the build checked, when on */
void cachecheck_TownBuilt(void);
/* the town's walk map a load put over its build (ls.c ls_PutTownGround): taken as built, when on */
void cachecheck_TownLoaded(void);

#endif
