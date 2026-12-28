/* The port's network overview (include/netstats.h, docs/network.md). It reads the link, the server's overview and
   netrec's turn figures, and writes only its own state: no message, no hash, no shared generator. */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "d2_types.h"
#include "d2.h"
#include "ts_texture.h"
#include "shp.h"
#include "dik.h"
#include "di_input.h"
#include "f3gm.h" /* ai_GameFlags */
#include "net.h"
#include "lnk.h"
#include "srv.h"
#include "netrec.h"
#include "netsum.h"
#include "netstats.h"

#define NS_KEY DIK_GRAVE
#define NS_SAMPLE_MS 1000
/* the recent figures are those of the last NS_SAMPLES - 1 samples, 10 s */
#define NS_SAMPLES 11
#define NS_LINES (SRV_PLAYERS + 6)
#define NS_LINE 0x60 /* d2_DrawTextBox's longest word */
#define NS_FONT 0x54 /* the chat strip's (form misc\quickchat: _FONT+1) */
/* below the top bar (sv.c sv_BarShape, 0x40 high); the chat strip and the console sit at the bottom */
#define NS_X 8
#define NS_Y 0x48
/* a link this long without a packet from its peer is stalling: its keepalives come every 100 ms (link.zig) */
#define NS_STALL_MS 500

typedef struct {
  Uint64 at;
  int link; /* net_LinkStats */
  LNKSTATS own;
  int hosted; /* srv_Overview */
  SRVOVERVIEW srv;
  NRTURNSTATS turns;
  unsigned int frames;
} NSSAMPLE;

static int ns_Shown, ns_Trace, ns_Active, ns_KeyDown;
static NSSAMPLE ns_Ring[NS_SAMPLES];
static int ns_Head, ns_Count;
static unsigned int ns_Frames, ns_Drawn;
static Uint64 ns_TracedAt;
static char ns_Lines[NS_LINES][NS_LINE];
static int ns_LineCount;
static struct {
  int seen, apart, year, hour, min;
} ns_Verdict;
static struct {
  int x, y, w, h;
} ns_Box;

void netstats_Configure(const char *cmd) {
  if (strstr(cmd, "NETSTATS") != 0) {
    ns_Shown = 1;
    ns_Trace = 1;
  }
}

void netstats_Desync(int apart, int year, int hour, int min) {
  ns_Verdict.seen = 1;
  ns_Verdict.apart = apart;
  ns_Verdict.year = year;
  ns_Verdict.hour = hour;
  ns_Verdict.min = min;
}

static const NSSAMPLE *ns_Sample(int back) { return &ns_Ring[(ns_Head - back + NS_SAMPLES) % NS_SAMPLES]; }

/* German numbers: a decimal comma */
static void ns_Rate(char *out, unsigned int bytes, Uint64 ms) {
  unsigned int tenths = ms > 0 ? (unsigned int)((Uint64)bytes * 10000 / 1024 / ms) : 0;

  sprintf(out, "%u,%u KB/s", tenths / 10, tenths % 10);
}

static void ns_Health(char *out, int lost, const LNKSTATS *l) {
  if (lost)
    strcpy(out, "getrennt");
  else if (l->silentMs >= NS_STALL_MS)
    sprintf(out, "still %u,%u s", l->silentMs / 1000, l->silentMs % 1000 / 100);
  else
    strcpy(out, "ok");
}

static void ns_LinkLine(const char *who, int lost, const LNKSTATS *now, const LNKSTATS *then) {
  char health[24];

  ns_Health(health, lost, now);
  if (lost)
    snprintf(ns_Lines[ns_LineCount++], NS_LINE, "%s: %s", who, health);
  else
    snprintf(ns_Lines[ns_LineCount++], NS_LINE, "%s: %u ms, %u wdh., %s", who, now->rttMs,
             then != 0 ? now->resent - then->resent : 0, health);
}

/* the lines of the newest sample, its recent figures against the oldest one kept */
static void ns_Compose(void) {
  const NSSAMPLE *s = ns_Sample(0);
  const NSSAMPLE *o = ns_Sample(ns_Count - 1);
  Uint64 span = s->at - o->at;
  unsigned int sent = 0, received = 0, peak = 0, fps;
  char up[24], down[24];
  int i, k;

  ns_LineCount = 0;
  if (s->hosted) {
    for (i = 0; i < SRV_PLAYERS; i++) {
      char who[40], name[17];
      int same = ns_Count > 1 && o->hosted && o->srv.players[i].index == s->srv.players[i].index;

      if (s->srv.players[i].index < 0)
        continue;
      memcpy(name, s->srv.players[i].name, 16);
      name[16] = 0;
      if (name[0] == 0)
        sprintf(name, "Spieler %d", s->srv.players[i].index + 1);
      sprintf(who, s->srv.players[i].host ? "%s (Host)" : "%s", name);
      ns_LinkLine(who, s->srv.players[i].lost, &s->srv.players[i].link, same ? &o->srv.players[i].link : 0);
      /* the host's own link is the loopback: what goes over the network are the others' */
      if (same && !s->srv.players[i].host) {
        sent += s->srv.players[i].link.sentBytes - o->srv.players[i].link.sentBytes;
        received += s->srv.players[i].link.receivedBytes - o->srv.players[i].link.receivedBytes;
      }
    }
  } else if (s->link >= 0) {
    ns_LinkLine("Server", s->link == 0, &s->own, ns_Count > 1 && o->link >= 0 ? &o->own : 0);
    if (ns_Count > 1 && o->link >= 0) {
      sent = s->own.sentBytes - o->own.sentBytes;
      received = s->own.receivedBytes - o->own.receivedBytes;
    }
  } else
    strcpy(ns_Lines[ns_LineCount++], "Server: keine Verbindung");
  snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Z\xfcge: %d da, Vorlauf %d", s->turns.held, s->turns.lookahead);
  for (k = 0; k < ns_Count - 1; k++)
    if (ns_Sample(k)->turns.peakMs > peak)
      peak = ns_Sample(k)->turns.peakMs;
  snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Warten (%u s): %ux, %u ms, l\xe4ngstes %u ms",
           (unsigned int)((span + 500) / 1000), s->turns.waits - o->turns.waits, s->turns.waitMs - o->turns.waitMs,
           peak);
  ns_Rate(up, sent, span);
  ns_Rate(down, received, span);
  snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Senden %s, Empfang %s", up, down);
  fps = span > 0 ? (unsigned int)((Uint64)(s->frames - o->frames) * 1000 / span) : 0;
  snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Bilder/s: %u", fps);
  if (ns_Verdict.seen && ns_Verdict.apart)
    snprintf(ns_Lines[ns_LineCount++], NS_LINE, "DESYNC seit %02d:%02d (Jahr %d)", ns_Verdict.hour, ns_Verdict.min,
             ns_Verdict.year);
  else if (s->hosted && s->srv.judged)
    snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Sync: ok, gepr\xfc" "ft bis %02d:%02d", s->srv.hour, s->srv.min);
  else if (ns_Verdict.seen)
    snprintf(ns_Lines[ns_LineCount++], NS_LINE, "Sync: wieder gleich seit %02d:%02d", ns_Verdict.hour,
             ns_Verdict.min);
  else
    strcpy(ns_Lines[ns_LineCount++], "Sync: ok");
}

static void ns_TraceLines(void) {
  char buf[NS_LINES * (NS_LINE + 3) + 80];
  int i, n = 0;

  for (i = 0; i < ns_LineCount; i++)
    n += sprintf(buf + n, "%s%s", i ? " | " : "", ns_Lines[i]);
  sprintf(buf + n, " || drawn %u, box %d,%d %dx%d of %dx%d", ns_Drawn, ns_Box.x, ns_Box.y, ns_Box.w, ns_Box.h,
          d2_ScreenWidth, d2_ScreenHVar);
  netsum_Trace("netstats: %s", buf);
}

void netstats_Frame(void) {
  NSSAMPLE *s;
  Uint64 now;
  int down;

  if ((ai_GameFlags & GAME_NETWORK) == 0 || !netrec_Budgeted()) {
    if (ns_Active) {
      ns_Active = 0;
      ns_Count = 0;
      memset(&ns_Verdict, 0, sizeof(ns_Verdict));
    }
    return;
  }
  ns_Active = 1;
  down = kb_Down[NS_KEY] != 0;
  if (down && !ns_KeyDown && d2_FocusedInput == 0)
    ns_Shown = !ns_Shown;
  ns_KeyDown = down;
  ns_Frames++;
  now = SDL_GetTicks();
  if (ns_Count > 0 && now - ns_Sample(0)->at < NS_SAMPLE_MS)
    return;
  ns_Head = (ns_Head + 1) % NS_SAMPLES;
  if (ns_Count < NS_SAMPLES)
    ns_Count++;
  s = &ns_Ring[ns_Head];
  s->at = now;
  s->link = net_LinkStats(&s->own);
  s->hosted = (ai_GameFlags & GAME_HOST) != 0 && srv_Overview(&s->srv);
  netrec_TurnStats(&s->turns);
  s->frames = ns_Frames;
  ns_Compose();
  if (ns_Trace && ns_Shown && now - ns_TracedAt >= NETSTATS_TRACE_MS) {
    ns_TracedAt = now;
    ns_TraceLines();
  }
}

void netstats_Draw(void) {
  int font = d2_CurrentFont;
  int i, w = 0, fh;

  if (!ns_Shown || !ns_Active || ns_LineCount == 0)
    return;
  d2_SetFont(NS_FONT);
  fh = d2_FontHeight_val;
  for (i = 0; i < ns_LineCount; i++) {
    int lw = d2_TextWidth(ns_Lines[i], NS_FONT);

    if (lw > w)
      w = lw;
  }
  ns_Box.x = NS_X - 4;
  ns_Box.y = NS_Y - 2;
  ns_Box.w = w + 8;
  ns_Box.h = ns_LineCount * fh + 4;
  d2_DrawTexNow(ns_Box.x, ns_Box.y, ns_Box.w, ns_Box.h, d2_CaptionTex->d3dtex, 0.7f);
  /* wider than the longest line, so that d2_DrawTextBox breaks none */
  for (i = 0; i < ns_LineCount; i++)
    d2_DrawTextBox(NS_X, NS_Y + i * fh, w + 0x20, fh, d2_ScreenSurf, ns_Lines[i], 0);
  ns_Drawn++;
  d2_SetFont(font);
}
