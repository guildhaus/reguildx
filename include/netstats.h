/* The port's network overview (src/netstats.c, docs/network.md): a few lines in the screen's top left corner during a
   network game, which the "^" key (DIK_GRAVE) shows and hides. They show what this machine knows: its link to the
   server (lnk.h), on the host every player's link as the server in its process sees it (srv.h srv_Overview), the
   turns in hand and the waits for them (netrec.h), the frames and the desync check's verdicts. Presentation only:
   nothing of it is sent, hashed or read by the simulation. NETSTATS on the command line starts it shown and writes its
   lines to the trace (netsum.h netsum_Trace) every NETSTATS_TRACE_MS, for a test without a window. */
#ifndef NETSTATS_H
#define NETSTATS_H

#define NETSTATS_TRACE_MS 10000

void netstats_Configure(const char *cmd);
/* each sv_RunFrame: the key, the frame count and once a second the figures */
void netstats_Frame(void);
/* in sv_RunFrame's 2D drawing, over the status text and under the pointer */
void netstats_Draw(void);
/* cm.c's CMSYS_DESYNC handler: the server's verdict on a minute */
void netstats_Desync(int apart, int year, int hour, int min);

#endif
