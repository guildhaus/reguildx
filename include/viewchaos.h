/* The port's VIEWCHAOS=<seed>, a test's (tools/netsim.zig --view-chaos): this machine's view changes by itself, by its
   own generator from the seed, at its frames: the town's camera scrolls, zooms, turns, jumps and flies to a building, a
   building's room is shown and left, the panel shows a building, a character of the player's or a cart of his, a
   read-only window of the panel's is opened and closed, the graphics and sound options change. The other machines'
   views differ, and the logs still agree: the View never feeds back into the World (docs/lockstep.md). It issues no
   player command and clicks nothing. */
#ifndef VIEWCHAOS_H
#define VIEWCHAOS_H

/* from the command line (netrec.c) */
void viewchaos_Configure(unsigned int seed);
/* a frame of the game screen with no window open (sv_RunFrame), after the test player's (testplay.h) */
void viewchaos_Frame(void);
/* the arrow key the camera's scroll holds down, 0 for none (sv.c sv_ScrollKey) */
extern int viewchaos_ScrollKey;
/* while one of its changes runs, the frame's nesting it runs in (sv_FrameNest), else -1: a message sent by the change
   is traced, "viewchaos: sent", which fails the netsim run (cm.c cm_QueueSend). The frames a change runs inside (a
   room's scene loading) send as every frame does, and a message the change causes later is not seen here: the logs'
   check finds what they do */
extern int viewchaos_Acting;
/* 1 when the frame at the frame stack's depth is a window it opened and its time is over: the frame pops it as a
   right click does (sv_RunFrame) */
int viewchaos_ClosesWindow(int depth);
/* 1 while it shows a building or leaves it */
int viewchaos_ShowsBuilding(void);

#endif
