/* cmscene.c -- Cutscenes: council sessions, trials, duels, executions, weddings, births and auctions, the scene loop
   and the message box. */
#include "d2_types.h"
#include "txt_views.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "net.h"
#include "aishared.h" /* ai_HumanLeft, ai_FirstHomePlayer, the events' region */
#include "cm.h"
#include "cmscene.h"
#include "d2.h"
#include "d3.h"

struct D3SKYLAYER;
struct D3SKY;
struct D3SKYLAYER *d3sky_CreateLayer(struct D3SKY *s, int first, char *tex,
                                     D3TEXFLAGS flags, float scale,
                                     float offset, float vscale,
                                     float voffset); /* 0x45d880 */
#include "d3_tools.h"
#include "d3_quad.h"
#include "d3_light.h"
#include "di_input.h"
#include "evt.h"
#include "data_views.h"
#include "menu_types.h"
#define GAPDATA __declspec(align(1)) unsigned char

/* full rebuild: the symbols whose original addresses the code above spells literally */
extern GAPDATA full_data_602568[];

/* the block at 0x936420 is 0x24 bytes: the count then the eight player states at +4 (one object, so the
   0x24-byte memset / memcpy in 0x4cd580 and 0x4cdxx cannot run over a neighbour that LINK placed there) */

#include "f3init.h"
#include "sv.h"
#include "sv_quickjump.h" /* SVQUICKJUMP: sv_QuickJump.panelFlag */
#include "ahm.h"
#include "ai.h"
#include "ch.h"
#include "d3_anim.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_int_io.h"
#include "d3_interface.h"
#include "d3_io_a.h"
#include "d3_io_t.h"
#include "d3_sky.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "err.h"
#include "f3snd.h"
#include "io_text.h"
#include "ls.h"
#include "main.h"
#include "mem.h"
#include "msx.h"
#include "rd.h"
#include "sblib.h"
#include "tb.h"
#include "tr.h"
#include "d3_pose.h"
#include "sv_t.h"
#include "lc.h"
#include "shp.h"
#include "f3gm_types.h"
#include "f3gm.h"
#include "he.h"
#include "amt.h"
#include "am_types.h"
#include "mission.h"
#include "gv.h"
#include "poker.h"
#include "gfx.h"
#include "rt.h"
#include "netsum.h"
#include "rng.h"
#include "testplay.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
#define CM_KEEPER_FLAG                                                                               \
  0x800000 /* flags1c8 bit 23 (he.c HE_LOVER_FLAG: has a keeper; f3gm.c ORD_F1C8_ANEW): message 0x19 \
              may not set it on a character that has it */
typedef struct
    CMCUTTYPEMSG { /* 0x7c bytes, the data of the system message 0x11 cm_RunSceneParty sends (cm_SendExSysMessage) */
  int party;       /* 0x00, the party's id (G28REC.id) */
  char text[0x78]; /* 0x04, "cut_type:%i" with the scene kind */
} CMCUTTYPEMSG;
typedef struct
    CMNOTE { /* 0x8f8 bytes, a long message (AIMSG) with its texts right after it, as cm_SendPartyNote builds it */
  AIMSG head;       /* 0x00 */
  char text[0x800]; /* 0xf8, the text, then the second one (textFlags 0x10) */
} CMNOTE;
typedef struct
    CMFIELD { /* the head of one field of a field block (G17FIELDS.buf); its values follow at 0x04 */
  signed char size;      /* 0x00, a value's size: 1, 2 or 4 bytes */
  signed char n;         /* 0x01, the values */
  unsigned short offset; /* 0x02, the field's offset in the record */
  int values[1];         /* 0x04, the values */
} CMFIELD;
typedef struct
    CMGRENADE {  /* 0x10 bytes, one of the 32 thrown bombs of cm_GrenadesArr */
  D3OBJECT *obj; /* the object "ob_BOMBE", 0 = a free slot */
  D3PATH *anim;  /* 0x04, its flight path (d3anim_CreatePath) */
  int x, y;      /* 0x08, the target cell */
} CMGRENADE;

/* unit split: the declarations of cm before the moved functions */
#define G20_ME (ai_Chars[ai_PlayerId].netId)

int cm_DialogFrameFlags =
    464838;                   /* 0x60d360, the frame wait of the dialogs ( */
int cm_SceneDuration = 10;    /* 0x60d364 */
int cm_TextBox = -1;          /* 0x60d368 */
int cm_SceneEnterScript = -1; /* 0x60d36c, -1 or the object waited for ( */
int cm_DuelVariantCount =
    1; /* 0x60d370, the number of duel variants in cm_VariantsDuel (cm_DuelInitVariants) */
int cm_DialogLength = 1; /* 0x60d374 */
int cm_StoredScene;       /* 0x925510 */
G28REC cm_Parties_arr[CM_PARTY_RECORDS]; /* 0x925520 */
AICHAR *
    cm_DuelRightPtr; /* 0x92bca0, the right duellist: cm_RunDuel's copy of its character record */
AICHAR *cm_DuelLeftPtr; /* 0x92bca4, the left duellist (the copy) */
int cm_VariantsDuel
    [128]; /* 0x92bcc0, the shuffled order of the duel variants (gm_Shuffled fills it) */
int cm_OrderTicksVal;                   /* 0x92bec0 */
unsigned short cm_DisabledObjsArr[768]; /* 0x92bee0 */
unsigned int cut_RandomState; /* 0x92c4e0, the random seed of the scenes */
CMKIND cm_KindsArr
    [12]; /* 0x92c500, the scene kind table: run, callbacks, flag, check (cm_RegisterSceneKind) */
char cm_SceneState[1152];     /* 0x92c600 */
CHARACTER *cm_SceneChars[16]; /* 0x92ca80 */
int cmscene_SavedGroupNo;          /* 0x92cac0 */
CMCUTINFO cm_CutInfos[16];    /* 0x92cae0 */
float cm_OrderChancesTbl[0xb4];  /* 0x9300a0 */
int cm_TallyNo =
    0; /* 0x6f0d68, the "no" pictures of the deposition tally (cm_TallyStack's stack 1) */
int cm_TallyYes =
    0; /* 0x6f0d6c, the "yes" pictures of the deposition tally (cm_TallyStack's stack 0) */
int cm_TallyAbstain =
    0; /* 0x6f0d70, the abstentions of the deposition tally (cm_TallyStack's stack 2) */
struct AICHAR *cm_CutChar = 0; /* 0x6f0d74 */
int cm_PartyTurn = 0;          /* 0x6f0d78 */
int cm_ScenePartyRuns = 0;     /* 0x6f0d7c */
int cm_SceneTicks = 0;         /* 0x6f0d80 */
int cm_SceneDeadline = 0;      /* 0x6f0d84 */
int cm_SceneTimedOut = 0;      /* 0x6f0d88 */
int cm_SkipEvents = 0;         /* 0x6f0d8c */
G28REC *cm_CurrentFight =
    0;               /* 0x6f0d90, the scene party running (cm_ExecCutscene) */
int cm_DuelOver = 0; /* 0x6f0d94 */
unsigned int cm_SceneInflateFlags = 0; /* 0x6f0d98 */
int cm_SceneDepth = 0;                 /* 0x6f0d9c, the scene nesting depth */
D2FADE *cm_SceneFade = 0;              /* 0x6f0da0, the fade */
unsigned int cm_FightStart = 0;        /* 0x6f0da4, fight start (d3_Time) */
unsigned char cm_DuelScore[2] = {
    0}; /* 0x6f0da8, the damage taken by the left / right duellist (cm_DuelShotAction adds it, cm_RunDuel heals it back) */
unsigned char cm_DuelLeftInsultWon =
    0; /* 0x6f0daa, the left duellist won the insult round (cm_DuelRound): the right one shoots worse */
unsigned char cm_DuelRightInsultWon =
    0; /* 0x6f0dab, the right duellist won the insult round: the left one shoots worse */
unsigned char cm_DuelLeftRollWon =
    0; /* 0x6f0dac, the left duellist won the roll round (cm_DuelRound): the right one's shot does less damage */
unsigned char cm_DuelRightRollWon =
    0; /* 0x6f0dad, the right duellist won the roll round: the left one's shot does less damage */
int cm_DuelVariantPos =
    0; /* 0x6f0db0, the cursor into cm_VariantsDuel (cm_DuelVariant advances it) */
struct D3SKYLAYER *cm_SkyLayer = 0; /* 0x6f0db4 */
struct D3SKY *cm_SceneSky = 0;      /* 0x6f0db8 */
struct D3TRAIN *cm_SceneRain = 0;   /* 0x6f0dbc */
int cm_DialogStart = 0;             /* 0x6f0dc0 */
char cm_MessageBoxOpen = 0;         /* 0x6f0dc4 */

/* 0x4d8b50, shows the fight time (d3_Time minus the start 0x6f0da4, 14 ms per tick) as "mm : ss : ms ms" in a box at the top */

void cm_DrawFightTime(void) {
  char buf[128];

  d2_SetFont(0x54);
  sprintf(buf, "%2i : %2i : %3i ms", (d3_Time - cm_FightStart) * 14 / 60000,
          (d3_Time - cm_FightStart) * 14 / 1000 % 60,
          (d3_Time - cm_FightStart) * 14 % 1000);
  d2_DrawTextBox(0, 10, 200, 24, d2_ScreenSurf, buf, 0x30);
}
/* 0x4d8c40, frees the 16 slots of 0x92ca80 */

void cm_DeleteSceneChars(void) {
  int i;

  for (i = 0; i < 16; i++) {
    if (cm_SceneChars[i] != 0)
      cm_DeleteChar(cm_SceneChars[i]);
  }
}

/* ---- cut.c (joined) ---- */

/* 0x4d8c70, draws the next picture 0x4df of a stack (o + 0x2c counts them, 10 up each) on the window 0x6ed938 */
void cm_StackPicture(int unused, LCAMOUNTROW *o) {
  d2_WinOpenPic(0x8c, (short)(0x44 - (short)o->x2c * 10), 0x4df, d2_LastWindow);
  o->x2c++;
}
/* 0x4d8cb0, the fight result list (a) or one more picture of its three stacks: b set: the three headings (texts 0x12d3 / 0x12d4 / 0x12d5)
   in the window 0x6ed938 and the counters 0x6f0d6c / 0x6f0d68 / 0x6f0d70 cleared; else the next picture 0x4df of stack c (0, 1, 2) */

void cm_TallyStack(int a, int b, int c) {
  char buf[0x40];
  int o;

  if (b != 0) {
    d2_RemoveWindowObjects(d2_LastWindow, 1);
    txt_Format(buf, TXT_ABSETZUNG_ABSTIMMEN_STATUS);
    o = d2_CreateWinText(0, 0x20, buf, d2_LastWindow);
    d2_SetObjFont(o, 0x54);
    txt_Format(buf, TXT_ABSETZUNG_ABSTIMMEN_STATUS + 1);
    o = d2_CreateWinText(0, 0x3e, buf, d2_LastWindow);
    d2_SetObjFont(o, 0x54);
    txt_Format(buf, TXT_ABSETZUNG_ABSTIMMEN_STATUS + 2);
    o = d2_CreateWinText(0, 0x2f, buf, d2_LastWindow);
    d2_SetObjFont(o, 0x54);
    cm_TallyYes = 0;
    cm_TallyNo = 0;
    cm_TallyAbstain = 0;
    return;
  }
  if (c == 0) {
    d2_WinOpenPic((short)((cm_TallyYes * 5 + 0x28) * 2), 0x20, 0x4df, d2_LastWindow);
    cm_TallyYes++;
  } else if (c == 1) {
    d2_WinOpenPic((short)((cm_TallyNo * 5 + 0x28) * 2), 0x3e, 0x4df, d2_LastWindow);
    cm_TallyNo++;
  } else if (c == 2) {
    d2_WinOpenPic((short)((cm_TallyAbstain * 5 + 0x28) * 2), 0x2f, 0x4df, d2_LastWindow);
    cm_TallyAbstain++;
  }
}
#define CM_PARTY_ANSWERS 16
#define CM_NO_ANSWER (-1)
#define CM_NO_SLOT (-1)
/* the run of each party record, shared (saved: ls.c's game state block) */
enum {
  CM_RUN_NONE, /* its time has not come */
  CM_RUN_OPEN  /* answers are taken until the end */
};
typedef struct CMPARTYRUN {
  int id; /* the party's while not CM_RUN_NONE: a record ended or taken since drops it */
  int stage;
  unsigned deadline; /* a kind that asks: the game's tick (tb_GameTicks) its answers are taken until */
  unsigned asked;    /* the answer slots it waits for, a bit each */
  unsigned answered; /* those done */
  int answers[CM_PARTY_ANSWERS]; /* by slot, CM_NO_ANSWER none yet */
  int phase;    /* a kind that asks in phases: the one whose answers are taken, from 0 */
  unsigned rnd; /* the party's generator (cut_RandomState, cm_Random) between its phases, from its seed */
  int state[CM_RUN_STATE_WORDS]; /* the kind's: what its phases settled */
} CMPARTYRUN;
_Static_assert(CM_PARTY_RUN_WORDS == 6 + CM_PARTY_ANSWERS, "cm_SavePartyRuns' layout");
_Static_assert(CM_PARTY_ANSWERS <= 32, "CMPARTYRUN.asked's bits");
static CMPARTYRUN cm_PartyRuns[CM_PARTY_RECORDS];
/* a child's name: the answer slots 0 .. 3, the 16 bytes of AICHAR.first */
#define CM_BIRTH_NAME_SLOTS 4
/* the port's: a council session's outcome, which every machine settles in place when the party's run ends
   (cm_ResolveCouncil) and which its cutscene shows (cm_RunCouncilSession): per column the offices and voters it
   began with and its votes in order */
typedef struct CMSESSIONVOTE {
  int mode;       /* CMSESSIONREQ.mode: 1 a deposition, 2 an election */
  int office;     /* the office's index in its column's offices */
  int napp;       /* an election's applicants */
  int ids[4];     /* their netIds */
  int answer[6];  /* each voter's (CMCUTINFO.session.answer) */
  int click[6];   /* and how he gave it */
  int result;     /* a deposition: 1 the holder is deposed; an election: the winner's index, -1 none */
  int how;        /* an election: CM_ELECT_* */
} CMSESSIONVOTE;
enum { CM_ELECT_SINGLE, CM_ELECT_DRAWN, CM_ELECT_MAJORITY, CM_ELECT_TIE };
typedef struct CMSESSIONCOL {
  int kind;
  int decided; /* 0: amt_ElectOffices settled it, without the session */
  int n;
  AMTOFFICE offices[6];
  int nh;
  int holders[6];   /* the voters' netIds */
  int holderIdx[6]; /* their office's index in offices[] */
  int nvotes;
  CMSESSIONVOTE votes[6];
} CMSESSIONCOL;
static struct {
  int party; /* the session's party id, -1 none */
  CMSESSIONCOL cols[6];
} cm_SessionLog = {-1};

/* 0x4d8e20, plays a council session (the run function of scene kind 1; a: its party record, saved on entry and put back at
   the end). For each of the six columns of offices (6 .. 1: the sittings Wohnsitz, Kirche, Rat, Diebe, Wache, Zunft) it takes
   the offices amt_GetColumnOffices gives; a column that is not decided yet is only elected (amt_ElectOffices, on the host).
   Else the column's office holders (not held) become the party's voting members, the other present characters join as
   observers, and
   - every office with a deposition vote (amt_HasDeposalVote) is voted on (the "_ABSETZEN_*" voices, texts 0x12c4 .. 0x12d7):
     more yes than no deposes the holder (the host sends the office message 3), else the holder keeps it (message 1, or 4
     without a holder); the members' relations to the holder change by their answers;
   - every office open for applications (state 3, with applicants) is filled from its applicants (at most 4, AICHAR
     appliedOffice): a single one takes it, without voters one is drawn, else the members vote (texts 0x12d8 .. 0x12e5, a
     tie drawn with cm_Random); the host sends the office message 1 for the winner.
   The event scene "Sitzung_*.ed3" with the members' figures and its fly-in is loaded once per column when there is something
   to vote on, and left at the end of the column.
   The port's: presentation only, of the outcome every machine settled when the party's run ended (cm_ResolveCouncil,
   its log cm_SessionLog): the votes and results are the log's, nothing is elected or sent here */

void cm_RunCouncilSession(G28REC *a) {
  int columns[6] = {6, 5, 4, 3, 2, 1};
  char scene[6][0x30] = {"Sitzung_Wohnsitz.ed3", "Sitzung_Kirche.ed3",
                         "Sitzung_Rat.ed3",      "Sitzung_Diebe.ed3",
                         "Sitzung_Wache.ed3",    "Sitzung_zunft.ed3"};
  char fly[6][0x20] = {
      "sitzungen_flug_wohnsitz.esc", "sitzungen_flug_kirche.esc",
      "sitzungen_flug_rat.esc",      "sitzungen_flug_diebe.esc",
      "sitzungen_flug_wache.esc",    "sitzungen_flug_zunft.esc"};
  G28REC saved;
  AMTOFFICE offices[6];
  AICHAR *present[8]; /* the party's characters at the start */
  AICHAR *
      holders[6]; /* the column's office holders who are not held: the voters */
  int holderIdx[6]; /* their office's index in offices[] */
  AICHAR *applicants[4];
  LCAMOUNTROW holderRows[6], applicantRows[4], row;
  CMSESSIONREQ depose, elect;
  CMSESSIONCOL *col;
  CMSESSIONVOTE *vote;
  char name[0x100], name2[0x100];
  int tally[3]; /* the deposition answers: yes, no, abstain */
  int votes[4]; /* the votes per applicant */
  AICHAR *c, *holder, *challenger;
  GMHEAD *head;
  CMCUTINFO *s;
  struct MSXTRACK *sound;
  struct SBBANK *bankDepose, *bankElect;
  int loaded, view, viewBottom, viewTop, viewLeft;
  int npresent, k, kind, n, nh, m, left, nvoters, shown, napp, best, win, tie,
      r, i, j, e, slot;

  /* OURS-FIT (dead: both loops set left again): after the elections' holder rows loop the image reloads
     esi ([esp + 0x20]) before view's ebx ([esp + 0x24]) (tl:0x4c85be).
     A reload pair's order follows the candidates' record ids (notes/vc6-matching.md, "Loop-exit reloads swapped,
     solved by a dead first assignment"); an early first assignment of left (or of viewBottom) gives the TL's
     order (round 87) */
  left = 0;
  if (cm_SessionLog.party != a->id) {
    ai_CampaignStep(0x30, 0, 0, 0);
    return;
  }
  saved = *a;
  sound = 0;
  bankDepose = cm_LoadVoiceBank("ABSETZUNG.sbf", 0);
  bankElect = cm_LoadVoiceBank("AMTSWAHL.sbf", 0);
  cm_PlaySpecialTrack(0);
  npresent = 0;
  for (i = 0; i < a->used; i++) {
    c = gm_FindChar(a->members[i]);
    if (c != 0)
      present[npresent++] = c;
  }
  for (i = npresent; i < 8; i++)
    present[i] = 0;
  for (k = 0; k < 6; k++) {
    col = &cm_SessionLog.cols[k];
    kind = columns[k];
    n = col->n;
    memcpy(offices, col->offices, sizeof(offices));
    for (i = 0, nh = 0; i < col->nh; i++) {
      c = gm_FindChar(col->holders[i]);
      if (c != 0) {
        holderIdx[nh] = col->holderIdx[i];
        holders[nh] = c;
        nh++;
      }
    }
    if (col->decided == 0 || nh != col->nh)
      continue;
    for (i = n; i < 6; i++)
      holders[i] = 0;
    /* the members: the voters first, then the other present characters as observers */
    for (i = 0; i < nh; i++) {
      a->members[i] = holders[i]->netId;
      cm_CutInfos[i].playerId = holders[i]->netId;
      cm_CutInfos[i].session.observer = 0;
      cm_CutInfos[i].ready = 0;
      cm_CutInfos[i].valid = 1;
    }
    m = nh;
    for (i = 0; i < npresent; i++) {
      for (j = 0; j < nh; j++)
        if (cm_CutInfos[j].playerId == present[i]->netId)
          goto member; /* already a voter */
      a->members[m] = present[i]->netId;
      cm_CutInfos[m].playerId = present[i]->netId;
      cm_CutInfos[m].ready = 0;
      cm_CutInfos[m].valid = 1;
      cm_CutInfos[m].session.observer = 1;
      m++;
    member:;
    }
    a->used = (unsigned char)m;
    for (; m < 16; m++) {
      a->members[m] = -1;
      cm_CutInfos[m].playerId = -1;
    }
    sv_SyncText("");
    view = d2_OpenForm(0, 0, "cutscenes\\sitzung_main");
    d2_SetViewEnabled(view, 0);
    d2_PlaceMainWindow(view, 3);

    /* the depositions */
    left = 0;
    for (i = 0; i < col->nvotes; i++)
      if (col->votes[i].mode == 1)
        left++;
    loaded = 0;
    if (left != 0) {
      cm_LoadEventScene(scene[k]);
      if (sound == 0)
        sound = msx_PlayAmbient("Athmos\\Athmo_sitzung.mp3", 0x40);
      for (i = 0; i < nh; i++) {
        head = gm_CharNameRecord(holders[i]->id);
        if (head != 0)
          sprintf(name, "%i %s", holderIdx[i], head->name);
        else
          sprintf(name, "%i stallbursche_MANN", holderIdx[i]);
        cm_StartEventArg("cutscenes\\sitzungen\\sitzungen_create.esc", name);
      }
      for (i = 0; i < nh; i++) {
        sprintf(name, "%i", holderIdx[i]);
        cm_StartEventArg("cutscenes\\sitzungen\\sitzungen_create_2.esc", name);
      }
      txt_Format(name, (intptr_t)"cutscenes\\sitzungen\\%s", fly[k]);
      cm_WaitEvent(cm_StartEventArg(name, ""));
      loaded = 1;
      sv_SyncText("");
    }
    for (e = 0; e < col->nvotes; e++) {
      vote = &col->votes[e];
      j = vote->office;
      tally[0] = 0;
      tally[1] = 0;
      tally[2] = 0;
      if (vote->mode != 1)
        continue;
      for (i = 0, nvoters = 0; i < nh; i++)
        if (holders[i]->officeKind != 0)
          nvoters++;
      viewBottom = d2_OpenForm(0, 0, "cutscenes\\sitzung_bottom");
      d2_PlaceMainWindow(viewBottom, 3);
      viewTop = d2_OpenForm(0, 0, "cutscenes\\sitzung_top_absetzen");
      d2_PlaceMainWindow(viewTop, 3);
      left--;
      holder = gm_FindChar(offices[j].holder);
      challenger = gm_FindChar(offices[j].challenger);
      d2_SetForm(viewTop, 1);
      row.rec = holder;
      row.y = 0;
      row.pickable = 0;
      ai_AmountRowStatus(&row);
      ai_AmountRow(0x28, 0, d2_LastWindow, 0x54, &row, 1);
      d2_SetForm(viewTop, 2);
      cm_TallyStack(d2_LastWindow, 1, 0);
      cm_QueueVoice(-8, bankDepose, "_ABSETZEN_KAMMERN", kind - 1, 0x32);
      d2_SetViewEnabled(view, 1);
      d2_SetForm(view, 0);
      io_PrintText((intptr_t)"$C");
      io_PrintText(TXT_ABSETZUNG_UEBERSCHRIFT);
      io_PrintText(TXT_ABSETZUNG_INTRO, kind + TXT_KAMMER_PRAEP_DATIV,
                   kind + TXT_KAMMER_NAME_DATIV, challenger->id, holder->id);
      cm_RunSceneTicks(0x9c4);
      d2_SetForm(viewBottom, 0);
      d2_RemoveWindowObjects(d2_LastWindow, 1);
      if (nvoters > 0) {
        int step;

        step = (0x320 - d2_Pics[0x5da].w * nvoters) / (nvoters + 1);
        for (i = 0, shown = 0; i < nh; i++) {
          if (holders[i]->officeKind != 0) {
            holderRows[i].rec = holders[i];
            holderRows[i].y = 0;
            holderRows[i].pickable = 0;
            ai_AmountRowStatus(&holderRows[i]);
            ai_AmountRow((shown + 1) * step + d2_Pics[0x5da].w * shown, 0,
                         d2_LastWindow, 0x54, &holderRows[i], 0);
            shown++;
          }
        }
      }
      cm_RunSceneTicks(0x9c4);
      depose.mode = 1;
      depose.office = offices[j].office;
      depose.kind = offices[j].kind;
      depose.ids[0] = offices[j].holder;
      depose.ids[1] = offices[j].challenger;
      for (i = 0; i < nh; i++) {
        cm_CutInfos[i].session.answer = vote->answer[i];
        cm_CutInfos[i].session.click = vote->click[i];
      }
      d2_SetViewEnabled(view, 0);
      cm_RunSceneTicks(0x3e8);
      d2_SetViewEnabled(view, 1);
      /* each voter's answer: a picture on its stack, its voice and remark */
      for (i = 0; i < nh; i++) {
        s = &cm_CutInfos[i];
        if ((unsigned)s->session.answer >= 3)
          continue;
        c = gm_FindChar(s->playerId);
        tally[s->session.answer]++;
        d2_SetForm(view, 0);
        d2_Objs_ptr[holderRows[i].ctl[0]].highlighted = 1;
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC, c->id);
        cm_RunSceneTicks(0x3e8);
        d2_SetForm(view, 0);
        if (s->session.answer == 0) {
          cm_QueueVoice(c->id, bankDepose, "_ABSETZEN_JA", cm_Random(4), 100);
          io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_JA);
          if (s->session.click == 1)
            io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_KOMMENTARE_GUNST_PRO +
                             cm_Random(2),
                         challenger->id);
          else if (s->session.click == 2)
            io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_KOMMENTARE_RHETORIK_PRO +
                             cm_Random(2),
                         challenger->id);
          d2_SetForm(viewTop, 2);
          cm_TallyStack(d2_LastWindow, 0, 0);
        } else if (s->session.answer == 1) {
          cm_QueueVoice(c->id, bankDepose, "_ABSETZEN_NEIN", cm_Random(4), 100);
          io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_NEIN);
          if (s->session.click == 1)
            io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_KOMMENTARE_GUNST_CONTRA +
                             cm_Random(2),
                         holder->id, challenger->id);
          else if (s->session.click == 2)
            io_PrintText(
                TXT_ABSETZUNG_ABSTIMMEN_NPC_KOMMENTARE_RHETORIK_CONTRA +
                    cm_Random(2),
                holder->id);
          d2_SetForm(viewTop, 2);
          cm_TallyStack(d2_LastWindow, 0, 1);
        } else {
          cm_QueueVoice(c->id, bankDepose, "_ABSETZEN_ENTHALTUNG", cm_Random(4),
                        100);
          io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_NPC_ENTHALTUNG);
          d2_SetForm(viewTop, 2);
          cm_TallyStack(d2_LastWindow, 0, 2);
        }
        cm_RunSceneTicks(0xfa0);
        d2_Objs_ptr[holderRows[i].ctl[0]].highlighted = 0;
        cm_RunSceneTicks(0x3e8);
      }
      if (vote->result) {
        cm_QueueVoice(-8, bankDepose, "_ABSETZEN_ERGEBNIS_ABGESETZT",
                      cm_Random(3), 100);
        d2_SetForm(view, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_ERGEBNIS_ABGESETZT, tally[0],
                     tally[1], holder->id);
        cm_RunSceneTicks(0xfa0);
      } else {
        cm_QueueVoice(-8, bankDepose, "_ABSETZEN_ERGEBNIS_NICHT_ABGESETZT",
                      cm_Random(3), 100);
        d2_SetForm(view, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_ERGEBNIS_NEIN, tally[0], tally[1],
                     holder->id, holder->id);
        cm_RunSceneTicks(0xfa0);
      }
      d2_SetForm(view, 0);
      d2_SetViewEnabled(view, 0);
      io_PrintText((intptr_t)"$C");
      d2_CloseView(viewTop);
      d2_CloseView(viewBottom);
      cm_RunSceneTicks(0x3e8);
      sv_SyncText("");
    }

    /* the elections */
    left = 0;
    for (i = 0; i < col->nvotes; i++)
      if (col->votes[i].mode == 2)
        left++;
    if (left != 0 && loaded == 0) {
      cm_LoadEventScene(scene[k]);
      if (sound == 0)
        sound = msx_PlayAmbient("Athmos\\Athmo_sitzung.mp3", 0x40);
      for (i = 0; i < nh; i++) {
        head = gm_CharNameRecord(holders[i]->id);
        if (head != 0)
          sprintf(name2, "%i %s", holderIdx[i], head->name);
        else
          sprintf(name2, "%i stallbursche_MANN", holderIdx[i]);
        cm_StartEventArg("cutscenes\\sitzungen\\sitzungen_create.esc", name2);
      }
      for (i = 0; i < nh; i++) {
        sprintf(name2, "%i", holderIdx[i]);
        cm_StartEventArg("cutscenes\\sitzungen\\sitzungen_create_2.esc", name2);
      }
      txt_Format(name2, (intptr_t)"cutscenes\\sitzungen\\%s", fly[k]);
      cm_WaitEvent(cm_StartEventArg(name2, ""));
      loaded = 1;
      sv_SyncText("");
    }
    for (m = 0; m < col->nvotes; m++) {
      vote = &col->votes[m];
      j = vote->office;
      votes[0] = 0;
      votes[1] = 0;
      votes[2] = 0;
      votes[3] = 0;
      if (vote->mode != 2)
        continue;
      left--;
      elect.mode = 2;
      elect.office = offices[j].office;
      elect.kind = offices[j].kind;
      nvoters = 0;
      for (i = 0; i < nh; i++)
        if (amt_CanTakeOffice(holders[i], elect.kind) != 0 &&
            holders[i]->heldRounds == 0)
          nvoters++;
      viewBottom = d2_OpenForm(0, 0, "cutscenes\\sitzung_bottom");
      d2_PlaceMainWindow(viewBottom, 3);
      viewLeft = d2_OpenForm(0, 0, "cutscenes\\sitzung_left_wahl");
      d2_PlaceMainWindow(viewLeft, 2);
      d2_SetForm(viewLeft, 0);
      napp = 0;
      for (i = 0; i < vote->napp; i++) {
        c = gm_FindChar(vote->ids[i]);
        if (c != 0) {
          applicants[napp] = c;
          d2_SetForm(viewLeft, napp + 1);
          applicantRows[napp].rec = c;
          applicantRows[napp].y = 0;
          applicantRows[napp].x2c = 0;
          applicantRows[napp].pickable = 0;
          ai_AmountRowStatus(&applicantRows[napp]);
          ai_AmountRow((0xa0 - d2_Pics[0x5da].w) / 2, 0, d2_LastWindow, 0x54,
                       &applicantRows[napp], 1);
          elect.ids[napp] = c->netId;
          napp++;
        }
      }
      if (napp != vote->napp) {
        d2_CloseView(viewLeft);
        d2_CloseView(viewBottom);
        continue;
      }
      for (i = napp; i < 4; i++) {
        applicants[i] = 0;
        elect.ids[i] = -1;
      }
      cm_QueueVoice(-8, bankElect, "_INTRO", kind - 1, 100);
      cm_QueueVoice(-8, bankElect, "_BEWERBER", napp - 1, 0x1f4);
      d2_SetViewEnabled(view, 1);
      d2_SetForm(view, 0);
      io_PrintText((intptr_t)"$C");
      io_PrintText(TXT_AMTSWAHL_UEBERSCHRIFT);
      io_PrintText(TXT_AMTSWAHL_INTRO, kind + TXT_KAMMER_PRAEP_DATIV,
                   kind + TXT_KAMMER_NAME_DATIV, offices[j].kind + TXT_AEMTER_MAENNLICH);
      for (i = 0; i < napp; i++)
        io_PrintText(TXT_AMTSWAHL_LISTE_NPCENTSCHEID, applicants[i]->id,
                     applicants[i]->id);
      cm_RunSceneTicks(0x9c4);
      d2_SetForm(viewBottom, 0);
      d2_RemoveWindowObjects(d2_LastWindow, 1);
      if (nvoters > 0) {
        int step;

        step = (0x320 - d2_Pics[0x5da].w * nvoters) / (nvoters + 1);
        shown = 0;
        for (i = 0; i < nh; i++) {
          if (amt_CanTakeOffice(holders[i], elect.kind) != 0) {
            holderRows[i].rec = holders[i];
            holderRows[i].y = 0;
            holderRows[i].pickable = 0;
            ai_AmountRowStatus(&holderRows[i]);
            ai_AmountRow((shown + 1) * step + d2_Pics[0x5da].w * shown, 0,
                         d2_LastWindow, 0x54, &holderRows[i], 0);
            shown++;
          }
        }
      }
      cm_RunSceneTicks(0x9c4);
      if (vote->how == CM_ELECT_SINGLE) {
        /* a single applicant takes the office */
        cm_QueueVoice(-8, bankElect, "_ERGEBNIS", 0, 100);
        d2_Objs_ptr[applicantRows[0].ctl[0]].highlighted = 1;
        d2_SetForm(view, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_AMTSWAHL_ERGEBNIS_NUR_EIN_BEWERBER, applicants[0]->id,
                     offices[j].kind + TXT_AEMTER_MAENNLICH);
        cm_RunSceneTicks(0xfa0);
      } else if (vote->how == CM_ELECT_DRAWN) {
        /* nobody to vote: one is drawn */
        r = vote->result;
        cm_QueueVoice(-8, bankElect, "_ERGEBNIS", 1, 100);
        d2_SetForm(view, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_AMTSWAHL_ERGEBNIS_KEINE_ERNENNER_VORHANDEN);
        cm_RunSceneTicks(0x3e8);
        d2_Objs_ptr[applicantRows[r].ctl[0]].highlighted = 1;
        io_PrintText(TXT_AMTSWAHL_ERGEBNIS_KEINE_ERNENNER_VORHANDEN + 1,
                     applicants[r]->id);
        cm_RunSceneTicks(0xfa0);
      } else {
        for (i = 0; i < nh; i++) {
          cm_CutInfos[i].session.answer = vote->answer[i];
          cm_CutInfos[i].session.click = vote->click[i];
        }
        d2_SetViewEnabled(view, 0);
        cm_RunSceneTicks(0x3e8);
        d2_SetViewEnabled(view, 1);
        /* each voter's vote: its row and the applicant's row lit, a picture on the applicant's stack */
        for (i = 0; i < nh; i++) {
          s = &cm_CutInfos[i];
          if (s->session.answer != -1) {
            for (e = 0; e < napp; e++) {
              if (elect.ids[e] == s->session.answer) {
                d2_Objs_ptr[holderRows[i].ctl[0]].highlighted = 1;
                d2_SetForm(view, 0);
                io_PrintText((intptr_t)"$C");
                io_PrintText(TXT_AMTSWAHL_ABSTIMMEN_NPC, holders[i]->id);
                votes[e]++;
                cm_RunSceneTicks(0x3e8);
                d2_Objs_ptr[applicantRows[e].ctl[0]].highlighted = 1;
                d2_SetForm(viewLeft, e + 1);
                cm_StackPicture(e + 1, &applicantRows[e]);
                d2_SetForm(view, 0);
                io_PrintText(TXT_AMTSWAHL_ABSTIMMEN_NPC + 1, applicants[e]->id);
                cm_RunSceneTicks(0xfa0);
                d2_Objs_ptr[holderRows[i].ctl[0]].highlighted = 0;
                d2_Objs_ptr[applicantRows[e].ctl[0]].highlighted = 0;
                break;
              }
            }
          }
        }
        tie = vote->how == CM_ELECT_TIE;
        win = vote->result;
        if (tie == 0) {
          if (win != -1) {
            d2_Objs_ptr[applicantRows[win].ctl[0]].highlighted = 1;
            cm_QueueVoice(-8, bankElect, "_ERGEBNIS", 3, 100);
            d2_SetForm(view, 0);
            io_PrintText((intptr_t)"$C");
            io_PrintText(TXT_AMTSWAHL_ERGEBNIS_MEHRHEIT,
                         offices[j].kind + TXT_AEMTER_MAENNLICH,
                         applicants[win]->id);
            cm_RunSceneTicks(0xfa0);
          }
        } else if (win != -1) {
          /* a tie: the log's winner, drawn from the party's seed */
          cm_QueueVoice(-8, bankElect, "_ERGEBNIS", 2, 100);
          d2_SetForm(view, 0);
          io_PrintText((intptr_t)"$C");
          io_PrintText(TXT_AMTSWAHL_ERGEBNIS_PATT);
          cm_RunSceneTicks(0x3e8);
          d2_Objs_ptr[applicantRows[win].ctl[0]].highlighted = 1;
          io_PrintText(TXT_AMTSWAHL_ERGEBNIS_PATT + 1, applicants[win]->id);
          cm_RunSceneTicks(0xfa0);
        }
      }
      d2_SetForm(view, 0);
      io_PrintText((intptr_t)"$C");
      d2_SetViewEnabled(view, 0);
      d2_CloseView(viewLeft);
      d2_CloseView(viewBottom);
      cm_RunSceneTicks(0x3e8);
      sv_SyncText("");
    }
    if (loaded != 0) {
      cm_FadeToBlack();
      cm_RunSceneTicks(0x3e8);
      cm_WaitEventFull(cm_StartEventArg(
          "cutscenes\\sitzungen\\sitzungen_exit.esc", ""));
      cm_LeaveEventScene();
    }
    d2_CloseView(view);
  }
  cm_UnloadVoiceBank(bankDepose);
  cm_UnloadVoiceBank(bankElect);
  if (sound != 0)
    msx_StopAmbient(sound);
  cm_EndSpecialTrack();
  *a = saved;
  ai_CampaignStep(0x30, 0, 0, 0);
}
/* 0x4da9e0, the vote dialog "cutscenes\\sitzungen" (buttons from the text 0x12c6): the answer of the player's choice; *out the click */

int cm_AskDeposeVote(AICHAR *a, AICHAR *b, AICHAR *c, int *out) {
  int v, b1, b3, dlg, r;
  int tmp[1];

  *out = 0;
  v = d2_OpenForm(0, 0, "cutscenes\\sitzungen");
  d2_PlaceMainWindow(v, 1);
  d2_SetForm(v, 0);
  r = io_PrintText(TXT_ABSETZUNG_ABSTIMMEN_SPIELER, b->id, a->id);
  b1 = d2_GetWinObj(v, 0, r);
  d2_GetWinObj(v, 0, r + 1);
  b3 = d2_GetWinObj(v, 0, r + 2);
  dlg = d2_WinOpenSlider((d2_LastWindowPtr->w - 300) / 2 - 8, 8, 300, 0, 100,
                         0x75, 0x42, d2_LastWindow);
  cm_DialogTimer(dlg, 0x5dc, 1);
  r = ai_TrustedOfTwo(a, b, c, tmp);
  d2_ClickId = -1;
  while (sv_RunFrame(cm_AskDeposeVote, cm_DialogFrameFlags) != 0) {
    if (cm_DialogTimer(dlg, 0, 0) == 0)
      sv_PopRequest = 1;
    else if (d2_ClickId != -1) {
      r = 0;
      sv_PopRequest = 1;
      if (d2_PointerObj != b1)
        r = (d2_PointerObj != b3) + 1;
    }
  }
  d2_CloseView(v);
  return r;
}
/* 0x4dab50, the player's election vote dialog (the session member callback 0x4dada0, mode 2): b, the player's member, picks one of
   the applicants ids (netIds, up to 4) of the office office by its button under the text 0x12dc (fewer than two applicants
   of the office) / 0x12dd, before the timer slider (cm_DialogTimer, 1500 ms) runs out; returns the netId clicked, else the
   pick ai_TrustedOfFour proposes. *click is cleared; -1 when the office, its kind or every applicant is missing */

int cm_AskElectVote(unsigned char office, AICHAR *b, int *ids, int *click) {
  AMTOFFICE rec;
  AMTKIND kind;
  AICHAR
  *cand[4]; /* first the office's applicants, then the characters of ids */
  int btn[4];
  int proposed[1];
  AICHAR *c;
  int n, i, k, view, dlg, res;

  *click = 0;
  if (amt_GetOffice(office, &rec) == 0)
    return -1;
  if (amt_GetKind(rec.kind, &kind) == 0)
    return -1;
  k = amt_GetOfficeApplicants(rec.kind, 2, cand);
  for (i = 0, n = 0; i < 4; i++) {
    c = gm_FindChar(ids[i]);
    if (c != 0)
      cand[n++] = c;
  }
  if (n == 0)
    return -1;
  res = ai_TrustedOfFour(office, b, ids, proposed);
  view = d2_OpenForm(0, 0, "cutscenes\\sitzungen");
  d2_PlaceMainWindow(view, 1);
  d2_SetForm(view, 0);
  if (k < 2)
    io_PrintText(TXT_AMTSWAHL_ABSTIMMEN_SPIELER_EINZIGER_ERNENNER, b->id, b->id,
                 rec.kind + TXT_AEMTER_MAENNLICH);
  else
    io_PrintText(TXT_AMTSWAHL_ABSTIMMEN_SPIELER_MEHRERE_ERNENNER, b->id, b->id,
                 rec.kind + TXT_AEMTER_MAENNLICH);
  for (i = 0; i < n; i++)
    btn[i] = d2_GetWinObj(view, 0,
                          io_PrintText((intptr_t)"%ia[%1N3]$A", cand[i]->id));
  for (i = n; i < 4; i++)
    btn[i] = -1;
  dlg = d2_WinOpenSlider((d2_LastWindowPtr->w - 300) / 2 - 8, 8, 300, 0, 100,
                         0x75, 0x42, d2_LastWindow);
  cm_DialogTimer(dlg, 0x5dc, 1);
  d2_ClickId = -1;
  while (sv_RunFrame(cm_AskDeposeVote, cm_DialogFrameFlags) != 0) {
    if (cm_DialogTimer(dlg, 0, 0) == 0)
      sv_PopRequest = 1;
    else if (d2_ClickId != -1) {
      for (i = 0; i < n; i++) {
        if (d2_PointerObj == btn[i]) {
          res = cand[i]->netId;
          sv_PopRequest = 1;
          break;
        }
      }
    }
  }
  d2_CloseView(view);
  return res;
}
/* 0x4dada0, the session member callback for the player's character (cm_RunSceneParty, scene kind 1): r is the member's record, m
   the vote (cm_RunCouncilSession). No answer (-1) for an observer, or a character without an office or held; else the
   player is asked: mode 1 the deposition of the holder m->ids[0] by the challenger m->ids[1] (cm_AskDeposeVote), mode 2 the
   election among the applicants m->ids (cm_AskElectVote, when the character may take the office). The answer and its click
   go to r's session fields, r's text is cleared */

void cm_SessionAskPlayer(CMCUTINFO *r, void *ctx) {
  CMSESSIONREQ *m = ctx;
  AICHAR *c, *holder, *challenger;
  int res, click;

  r->session.answer = -1;
  r->session.click = -1;
  if (r->session.observer != 0)
    return;
  c = gm_FindChar(r->playerId);
  if (c == 0 || c->officeKind == 0 || c->heldRounds > 0)
    return;
  if (m->mode == 1) {
    holder = gm_FindChar(m->ids[0]);
    challenger = gm_FindChar(m->ids[1]);
    if (holder == 0 || challenger == 0)
      return;
    res = cm_AskDeposeVote(c, holder, challenger, &click);
    r->session.click = click;
    r->session.answer = res;
    sprintf(r->text, "");
  } else {
    if (m->mode != 2)
      return;
    if (amt_CanTakeOffice(c, m->kind) == 0)
      return;
    res = cm_AskElectVote(m->office, c, m->ids, &click);
    r->session.click = click;
    r->session.answer = res;
    sprintf(r->text, "");
  }
}
/* 0x4dae90, the session member callback for the other characters (cm_RunSceneParty, scene kind 1), as cm_SessionAskPlayer but the
   character decides itself: mode 1 the one of holder and challenger it trusts more (ai_TrustedOfTwo), mode 2 the applicant
   it trusts most (ai_TrustedOfFour); the answer and its click go to r's session fields, r's text is cleared */

void cm_SessionAskAI(CMCUTINFO *r, void *ctx) {
  CMSESSIONREQ *m = ctx;
  AICHAR *c, *holder, *challenger;
  int res, click;

  r->session.answer = -1;
  r->session.click = -1;
  if (r->session.observer != 0)
    return;
  c = gm_FindChar(r->playerId);
  if (c == 0 || c->officeKind == 0 || c->heldRounds > 0)
    return;
  if (m->mode == 1) {
    holder = gm_FindChar(m->ids[0]);
    challenger = gm_FindChar(m->ids[1]);
    if (holder == 0 || challenger == 0)
      return;
    res = ai_TrustedOfTwo(c, holder, challenger, &click);
    r->session.click = click;
    r->session.answer = res;
    sprintf(r->text, "");
  } else {
    if (m->mode != 2)
      return;
    if (amt_CanTakeOffice(c, m->kind) == 0)
      return;
    res = ai_TrustedOfFour(m->office, c, m->ids, &click);
    r->session.click = click;
    r->session.answer = res;
    sprintf(r->text, "");
  }
}
static const int cm_SessionColumns[6] = {6, 5, 4, 3, 2, 1};

static int cm_PartyAnswer(const G28REC *p, int slot);

/* the answer slot of the member netId (his index among the members), -1 none */
static int cm_AnswerSlot(const G28REC *p, int netId) {
  int i;

  for (i = 0; i < p->used && i < CM_PARTY_ANSWERS; i++)
    if (p->members[i] == netId)
      return i;
  return -1;
}

/* the applicants of the office o an election lists, as the original's session took them: the first o->applicants (at
   most 4) characters by slot that applied for its kind, -1 after them */
static void cm_CouncilApplicants(const AMTOFFICE *o, int ids[4]) {
  int i, n;

  for (i = 0, n = 0; i < 768 && n < o->applicants && n < 4; i++)
    if (ai_Chars[i].appliedOffice == o->kind)
      ids[n++] = ai_Chars[i].netId;
  for (; n < 4; n++)
    ids[n] = -1;
}
/* a human whose machine still plays */
int cm_HumanPlaying(const AICHAR *c) { return c != 0 && AICHAR_IS_HUMAN(c->kind) && !ai_HumanLeft(c); }
/* the run is resolved where the world went on meanwhile (a network game's clock runs while the members answer): a
   voter, holder, challenger or applicant who died or whose human left by then takes no part */
static int cm_CouncilPresent(const AICHAR *c) {
  return c != 0 && c->kind != AICHAR_DEAD && c->health > 0 && (!AICHAR_IS_HUMAN(c->kind) || !ai_HumanLeft(c));
}

/* the voter c's answer to the vote req on the j-th office of his column (CMSESSIONREQ, CMCUTINFO.session's
   answer, *click its click): his player's, a nibble per office of the run's answer of his slot (CM_SESSION_NONE:
   none), else what his own judgement gives (cm_SessionAskAI), which the original's dialog proposed when its time
   ran out. An election's nibble is an index into asked, the applicants as the question listed them: a vote for
   one who is no longer among req's counts as none. -1: no vote (an observer, or without an office) */
#define CM_SESSION_NONE 0xf
static int cm_SessionAnswer(const G28REC *p, AICHAR *c, CMSESSIONREQ *req, const int *asked, int j, int *click) {
  CMCUTINFO r;
  int slot, v, i, id;

  *click = -1;
  if (c->officeKind == 0 || c->heldRounds > 0 || (req->mode == 2 && amt_CanTakeOffice(c, req->kind) == 0))
    return -1;
  if (cm_HumanPlaying(c) && (slot = cm_AnswerSlot(p, c->netId)) != -1) {
    v = (cm_PartyAnswer(p, slot) >> (j * 4)) & CM_SESSION_NONE;
    if (v != CM_SESSION_NONE) {
      *click = v >> 2;
      if (req->mode == 1)
        return v & 3;
      id = asked[v & 3];
      for (i = 0; i < 4 && (id == -1 || req->ids[i] != id); i++)
        ;
      if (i < 4)
        return req->ids[i];
      *click = -1;
      return -1;
    }
  }
  memset(&r, 0, sizeof(r));
  r.playerId = c->netId;
  cm_SessionAskAI(&r, req);
  *click = r.session.click;
  return r.session.answer;
}

/* the session's bookings, from cm_RunCouncilSession (0x4d8e20), where the host took them: per column 6 .. 1 an
   undecided one is elected (amt_ElectOffices), a decided one has its depositions and elections voted on by its
   holders, the relations and office messages in place; a tie and a draw from the party's seed; at the end the
   offices brought in line (amt_UpdateOffices) */
static void cm_ResolveCouncil(G28REC *a) {
  CMSESSIONREQ req;
  CMSESSIONCOL *col;
  CMSESSIONVOTE *v;
  AMTOFFICE *o;
  AICHAR *holders[6], *applicants[4];
  AICHAR *c, *holder, *challenger;
  unsigned int seed;
  int tally[3], votes[4], asked[4];
  int k, n, nh, i, j, e, left, nvoters, napp, best, win, tie, r;

  memset(&cm_SessionLog, 0, sizeof(cm_SessionLog));
  cm_SessionLog.party = a->id;
  seed = cut_GetRandSeed();
  cut_RandSeed(a->seed);
  for (k = 0; k < 6; k++) {
    col = &cm_SessionLog.cols[k];
    col->kind = cm_SessionColumns[k];
    o = col->offices;
    n = col->n = amt_GetColumnOffices(col->kind, 6, o);
    for (i = 0, nh = 0; i < n; i++) {
      c = gm_FindChar(o[i].holder);
      if (cm_CouncilPresent(c) && c->heldRounds == 0) {
        col->holderIdx[nh] = i;
        col->holders[nh] = c->netId;
        holders[nh++] = c;
      }
    }
    col->nh = nh;
    if (amt_IsColumnDecided(col->kind) == 0) {
      amt_ElectOffices(col->kind, n, o);
      continue;
    }
    col->decided = 1;
    for (i = 0, left = 0; i < n; i++)
      if (o[i].state == 2)
        left++;
    for (j = 0; j < n && left != 0; j++) {
      if (amt_HasDeposalVote(col->kind, &o[j]) == 0)
        continue;
      left--;
      holder = gm_FindChar(o[j].holder);
      challenger = gm_FindChar(o[j].challenger);
      if (!cm_CouncilPresent(holder) || !cm_CouncilPresent(challenger))
        continue;
      v = &col->votes[col->nvotes++];
      v->mode = 1;
      v->office = j;
      req.mode = 1;
      req.office = o[j].office;
      req.kind = o[j].kind;
      req.ids[0] = o[j].holder;
      req.ids[1] = o[j].challenger;
      req.ids[2] = req.ids[3] = -1;
      tally[0] = tally[1] = tally[2] = 0;
      for (i = 0; i < nh; i++) {
        v->answer[i] = cm_SessionAnswer(a, holders[i], &req, req.ids, j, &v->click[i]);
        if ((unsigned)v->answer[i] < 3)
          tally[v->answer[i]]++;
      }
      v->result = tally[0] > tally[1];
      netsum_Trace("party %d: council column %d, office %d's deposition by %d votes to %d: %d", a->id, col->kind,
                   o[j].office, tally[0], tally[1], v->result);
      for (i = 0; i < nh; i++) {
        if (holders[i]->netId == holder->netId)
          continue;
        if (v->answer[i] == 0)
          cm_SendRelations(holders[i]->netId, holder->netId, -40, 1);
        else if (v->answer[i] == 1)
          cm_SendRelations(holders[i]->netId, holder->netId, 10, 1);
        else
          cm_SendRelations(holders[i]->netId, holder->netId, v->result ? -20 : 5, 1);
      }
      if (v->result)
        amt_SendOfficeMessage(o[j].office, 0, 0, 3, 0xff);
      else if ((c = gm_FindChar(o[j].holder)) != 0)
        amt_SendOfficeMessage(o[j].office, c, 0, 1, 0xff);
      else
        amt_SendOfficeMessage(o[j].office, 0, 0, 4, 0xff);
    }
    for (i = 0, left = 0; i < n; i++)
      if (o[i].state == 3 && o[i].applicants != 0)
        left++;
    for (j = 0; j < n && left != 0; j++) {
      if (o[j].state != 3 || o[j].applicants == 0)
        continue;
      left--;
      req.mode = 2;
      req.office = o[j].office;
      req.kind = o[j].kind;
      for (i = 0, nvoters = 0; i < nh; i++)
        if (amt_CanTakeOffice(holders[i], req.kind) != 0 && holders[i]->heldRounds == 0)
          nvoters++;
      cm_CouncilApplicants(&o[j], asked);
      for (i = 0, napp = 0; i < 4; i++)
        if (asked[i] != -1 && cm_CouncilPresent(c = gm_FindChar(asked[i]))) {
          applicants[napp] = c;
          req.ids[napp++] = c->netId;
        }
      if (napp == 0)
        continue;
      for (i = napp; i < 4; i++)
        req.ids[i] = -1;
      v = &col->votes[col->nvotes++];
      v->mode = 2;
      v->office = j;
      v->napp = napp;
      memcpy(v->ids, req.ids, sizeof(v->ids));
      if (napp == 1) {
        v->how = CM_ELECT_SINGLE;
        win = 0;
      } else if (nvoters == 0) {
        v->how = CM_ELECT_DRAWN;
        win = cm_Random(napp);
      } else {
        votes[0] = votes[1] = votes[2] = votes[3] = 0;
        for (i = 0; i < nh; i++) {
          v->answer[i] = cm_SessionAnswer(a, holders[i], &req, asked, j, &v->click[i]);
          for (e = 0; e < napp; e++)
            if (v->answer[i] != -1 && req.ids[e] == v->answer[i]) {
              votes[e]++;
              break;
            }
        }
        tie = 0;
        best = -1;
        win = -1;
        for (e = 0; e < napp; e++) {
          if (votes[e] > best) {
            tie = 0;
            best = votes[e];
            win = e;
          } else if (votes[e] == best)
            tie = 1;
        }
        v->how = tie ? CM_ELECT_TIE : CM_ELECT_MAJORITY;
        if (tie && win != -1) {
          r = cm_Random(napp);
          for (i = napp; i != 0; i--, r = (r + 1) % napp)
            if (votes[r] == best) {
              win = r;
              break;
            }
        }
      }
      v->result = win;
      netsum_Trace("party %d: council column %d, office %d elects among %d (%d): %d", a->id, col->kind, o[j].office,
                   napp, v->how, win);
      if (win != -1)
        amt_SendOfficeMessage(o[j].office, applicants[win], 0, 1, 0xff);
    }
  }
  amt_UpdateOffices();
  cut_RandSeed(seed);
}

/* the vote nibble of the answer: a deposition's 0 .. 2, an election's applicant index, with its click above */
static int cm_SessionNibble(const CMSESSIONREQ *req, int answer, int click) {
  int i;

  if (req->mode == 2) {
    for (i = 0; i < 4 && req->ids[i] != answer; i++)
      ;
    if (i == 4)
      return CM_SESSION_NONE;
    answer = i;
  }
  if ((unsigned)answer > 3)
    return CM_SESSION_NONE;
  return answer | (click > 0 && click < 3 ? click : 0) << 2;
}

static void cm_SendPartyAnswer(const G28REC *p, int slot, int value, int mask);
static void cm_SendPartyInput(const G28REC *p, int slot, int value, int mask, int done);
static int cm_RunStillOpen(const G28REC *p, int id);

/* a vote the session asks a holder for: the office's index j in his column, and its request */
typedef struct CMCOUNCILQ {
  int j;
  CMSESSIONREQ req;
} CMCOUNCILQ;

/* the votes the session asks the character c for, as the original's session asked a player (cm_SessionAskPlayer):
   in the decided column he holds an office of, per office its deposition (the deposition dialog) or its election
   of 2 or more applicants he may vote in (the election dialog); their count, at most 6 */
static int cm_CouncilQuestions(AICHAR *c, CMCOUNCILQ q[6]) {
  AMTOFFICE o[6];
  CMSESSIONREQ *req;
  int k, n, i, j, nq = 0;

  if (c->officeKind == 0 || c->heldRounds > 0)
    return 0;
  for (k = 0; k < 6; k++) {
    n = amt_GetColumnOffices(cm_SessionColumns[k], 6, o);
    for (i = 0; i < n && o[i].holder != c->netId; i++)
      ;
    if (i == n || amt_IsColumnDecided(cm_SessionColumns[k]) == 0)
      continue;
    for (j = 0; j < n; j++) {
      req = &q[nq].req;
      memset(req, 0, sizeof(*req));
      if (amt_HasDeposalVote(cm_SessionColumns[k], &o[j]) != 0) {
        req->mode = 1;
        req->ids[0] = o[j].holder;
        req->ids[1] = o[j].challenger;
        if (gm_FindChar(req->ids[0]) == 0 || gm_FindChar(req->ids[1]) == 0)
          continue;
      } else if (o[j].state == 3 && o[j].applicants != 0 && amt_CanTakeOffice(c, o[j].kind) != 0) {
        req->mode = 2;
        req->office = o[j].office;
        req->kind = o[j].kind;
        cm_CouncilApplicants(&o[j], req->ids);
        if (req->ids[1] == -1)
          continue;
      } else
        continue;
      q[nq++].j = j;
    }
    return nq;
  }
  return 0;
}


/* the session's questions on the machine of a player whose character holds an office of a decided column, each
   answer sent as it is given, then that he is done; a question the run has closed for is not asked */
static void cm_AskCouncil(G28REC *a) {
  CMCOUNCILQ q[6];
  CMSESSIONREQ *req;
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *holder, *challenger;
  int id = a->id, slot, k, n, res, click, nib;

  slot = cm_AnswerSlot(a, me->netId);
  if (slot == -1)
    return;
  n = cm_CouncilQuestions(me, q);
  for (k = 0; k < n; k++) {
    req = &q[k].req;
    holder = gm_FindChar(req->ids[0]);
    challenger = gm_FindChar(req->ids[1]);
    if (req->mode == 1 && (holder == 0 || challenger == 0))
      continue;
    if (!cm_QuestionBegin(id))
      return;
    /* the test player clicks the first button at once */
    click = 0;
    if (req->mode == 1)
      res = tp_ClicksCutscene() ? 0 : cm_AskDeposeVote(me, holder, challenger, &click);
    else
      res = tp_ClicksCutscene() ? req->ids[0] : cm_AskElectVote(req->office, me, req->ids, &click);
    if (!cm_QuestionOpen())
      return;
    cm_QuestionEnd();
    nib = cm_SessionNibble(req, res, click);
    if (nib != CM_SESSION_NONE)
      cm_SendPartyAnswer(a, slot, nib << (q[k].j * 4), CM_SESSION_NONE << (q[k].j * 4));
  }
  cm_AnswerDone(id);
}
/* 0x4daf80, the check function of the trial (scene kind 2, run function 0x4db700) for its party p: the six participants
   (members[0 .. 4], members[5] only with six or more) must exist, not be of kind 0xf and be alive, and one held (heldRounds)
   must not have an event 0x3d of its own (else code 6, else 7). The first failing slot gives the code: slot i the code
   i + 1, slot 4 the code 4 as slot 3 does, slot 5 the code 5; slot 1 tests the held state of participant 0, as the
   original does. All available: the participants of kind 6 / 7 get their invitation (texts 0x11d0 .. 0x11d5 with
   0x11d7, cm_SendPartyNote), 1. Else every participant of kind 6 / 7 but the held one is told why (texts 0x11d8 ..
   0x11df; the port's he_Notice, as the check runs on every machine, cm_DecideParties), the crimes go back to open
   (cm_SendHandOverCrimes), 0.
   The port's: a held participant's kidnap is that a thieves' guild holds him as its hostage (AIBLD.hostage, which the
   kidnap 0x3c sets, he_c.c he_RunKidnap), where the original looked for his ransom event 0x3d: its copies run at
   each machine's frames (flag 0x10) and free themselves there, so a shared check does not see them as one state */

/* whether a thieves' guild holds c as its hostage */
static int cm_IsHostage(const AICHAR *c) {
  const AIBLD *b;
  int i;

  for (i = 0, b = ai_lpBuildings; i < AI_MAX_BUILDINGS; i++, b++)
    if (b->type != 0 && ai_BTypesPtr[b->type].kind == gt_DIEBESGILDE && b->hostage == c->netId)
      return 1;
  return 0;
}

int cm_CheckTrial(G28REC *p) {
  char intro[0x40];
  char msg[0x200];
  AICHAR *c0, *c1, *c2, *c3, *c4, *c5, *held;
  int code;

  held = 0;
  code = 0;
  c0 = gm_FindChar(p->members[0]);
  if (c0 == 0 || c0->kind == AICHAR_DEAD || c0->health == 0)
    code = 1;
  else if (c0->heldRounds != 0) {
    held = c0;
    code = 7;
    if (cm_IsHostage(c0))
      code = 6;
  }
  c1 = gm_FindChar(p->members[1]);
  if (code == 0) {
    if (c1 == 0 || c1->kind == AICHAR_DEAD || c1->health == 0)
      code = 2;
    else if (c0->heldRounds != 0) {
      held = c0;
      code = 7;
      if (cm_IsHostage(c0))
        code = 6;
    }
  }
  c2 = gm_FindChar(p->members[2]);
  if (code == 0) {
    if (c2 == 0 || c2->kind == AICHAR_DEAD || c2->health == 0)
      code = 3;
    else if (c2->heldRounds != 0) {
      held = c2;
      code = 7;
      if (cm_IsHostage(c2))
        code = 6;
    }
  }
  c3 = gm_FindChar(p->members[3]);
  if (code == 0) {
    if (c3 == 0 || c3->kind == AICHAR_DEAD || c3->health == 0)
      code = 4;
    else if (c3->heldRounds != 0) {
      held = c3;
      code = 7;
      if (cm_IsHostage(c3))
        code = 6;
    }
  }
  c4 = gm_FindChar(p->members[4]);
  if (code == 0) {
    if (c4 == 0 || c4->kind == AICHAR_DEAD || c4->health == 0)
      code = 4;
    else if (c4->heldRounds != 0) {
      held = c4;
      code = 7;
      if (cm_IsHostage(c4))
        code = 6;
    }
  }
  c5 = gm_FindChar(p->members[5]);
  if (code == 0 && p->used >= 6) {
    if (c5 == 0 || c5->kind == AICHAR_DEAD || c5->health == 0)
      code = 5;
    else if (c5->heldRounds != 0) {
      held = c5;
      code = 7;
      if (cm_IsHostage(c5))
        code = 6;
    }
  }
  if (code == 0) {
    txt_Format(intro, (intptr_t)"%s", TXT_CUTSCENES_MB_PROZESS_OK_DORTHIN);
    if (AICHAR_IS_HUMAN(c0->kind)) {
      txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_OK_ANKLAEGER, c1->id);
      strcat(msg, intro);
      cm_SendPartyNote(c0, p, msg, "");
    }
    if (AICHAR_IS_HUMAN(c1->kind)) {
      txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_OK_ANGEKLAGTER, c0->id);
      strcat(msg, intro);
      cm_SendPartyNote(c1, p, msg, "");
    }
    if (AICHAR_IS_HUMAN(c2->kind)) {
      txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_OK_RICHTER, c0->id, c1->id);
      strcat(msg, intro);
      cm_SendPartyNote(c2, p, msg, "");
    }
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_OK_BEISITZER, c0->id, c1->id);
    strcat(msg, intro);
    if (AICHAR_IS_HUMAN(c3->kind))
      cm_SendPartyNote(c3, p, msg, "");
    if (AICHAR_IS_HUMAN(c4->kind))
      cm_SendPartyNote(c4, p, msg, "");
    if (c5 != 0 && AICHAR_IS_HUMAN(c5->kind)) {
      txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_OK_FOLTERKNECHT, c0->id, c1->id);
      strcat(msg, intro);
      cm_SendPartyNote(c5, p, msg, "");
    }
    return 1;
  }
  switch (code) {
  case 1:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCEL_ANKLAEGER);
    break;
  case 2:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCEL_ANGEKLAGTER);
    break;
  case 3:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCEL_RICHTER);
    break;
  case 4:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCEL_BEISITZER);
    break;
  case 5:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCEL_FOLTERKNECHT);
    break;
  case 6:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCELCAPTURED, held->id);
    break;
  case 7:
    txt_Format(msg, TXT_CUTSCENES_MB_PROZESS_CANCELJAIL, held->id);
    break;
  }
  if (c0 != 0 && c0 != held && AICHAR_IS_HUMAN(c0->kind))
    he_Notice(c0->netId, -1, msg, 0, 0x5f5, 0);
  if (c1 != 0 && c1 != held && AICHAR_IS_HUMAN(c1->kind))
    he_Notice(c1->netId, -1, msg, 0, 0x5f5, 0);
  if (c2 != 0 && c2 != held && AICHAR_IS_HUMAN(c2->kind))
    he_Notice(c2->netId, -1, msg, 0, 0x5f5, 0);
  if (c3 != 0 && c3 != held && AICHAR_IS_HUMAN(c3->kind))
    he_Notice(c3->netId, -1, msg, 0, 0x5f5, 0);
  if (c4 != 0 && c4 != held && AICHAR_IS_HUMAN(c4->kind))
    he_Notice(c4->netId, -1, msg, 0, 0x5f5, 0);
  if (c5 != 0 && c5 != held && AICHAR_IS_HUMAN(c5->kind))
    he_Notice(c5->netId, -1, msg, 0, 0x5f5, 0);
  cm_SendHandOverCrimes(p->members[0], p->members[0], p->crimeState, 0);
  return 0;
}

/* the port's: a trial's shared run (cm_SharedKinds[2]). Its phases are cm_RunTrial's questions in their order, each
   numbered as the plan's mode that asks it (cm_TrialAskPlayer): the plea, the torture, the instrument, the
   torturer's mercy, the votes, the sentence; what they settled is the run's state, and the bookings come at its end
   (cm_ResolveTrial) */
enum { CM_TRIAL_PLEA, CM_TRIAL_TORTURE, CM_TRIAL_INSTRUMENT, CM_TRIAL_MERCY, CM_TRIAL_VOTE, CM_TRIAL_SENTENCE };
typedef struct CMTRIALRUN {
  AIPLAN plan;   /* as cm_RunTrial builds it */
  float sum;     /* the crimes' guilt, the plan's score before the plea */
  int called;    /* 1: called off, nothing booked */
  int asked;     /* the accuser was asked whether to torture */
  int torture;   /* his answer, 1 yes */
  int sel;       /* the instrument he picked */
  int votes[3];  /* the judge's and the assessors' (1 for the accused), -1 none */
  int sentence;  /* -1 none */
  int pad[2];
} CMTRIALRUN;
_Static_assert(sizeof(CMTRIALRUN) <= CM_RUN_STATE_WORDS * sizeof(int), "CMPARTYRUN.state");

static CMTRIALRUN *cm_TrialOf(const G28REC *p) { return (CMTRIALRUN *)cm_PartyRuns[p - cm_Parties_arr].state; }

/* the trial's outcome, which every machine settles in place at its end and its cutscene shows (cm_RunTrial): the
   run's state and the crimes as they were read */
typedef struct CMTRIALLOG {
  int party; /* -1 none */
  CMTRIALRUN t;
  int ncrimes;
  CRIME crimes[32];
} CMTRIALLOG;
static CMTRIALLOG cm_TrialLogs[4] = {{-1}, {-1}, {-1}, {-1}};
static int cm_TrialLogNext;

static const CMTRIALLOG *cm_TrialLogOf(int party) {
  int i;

  for (i = 0; i < 4; i++)
    if (cm_TrialLogs[i].party == party)
      return &cm_TrialLogs[i];
  return 0;
}

#define CM_WAIT_VOICE(h)                                                       \
  if ((h) != 0) {                                                              \
    do {                                                                       \
      if (sb_IsPlaying(h) == 0)                                                \
        break;                                                                 \
      cm_WaitTicks(1);                                                         \
    } while (1);                                                               \
  }                                                                            \
  cm_WaitTicks(1) /* waits until the voice sample h has played */

/* 0x4db700, the trial (the run function of scene kind 2, checked by cm_CheckTrial) of the party m in "Gericht.ed3": the
   participants are m->members[0 .. 5] (c0 the accuser, c1 the accused, c2 the judge, c3 / c4 the assessors, c5 a sixth
   one; the request plan carries them as ids). The judge opens (texts 0x1491 / 0x1492), the accuser states the charge
   (0x1499), every group of crimes of the same law is read (gv_CrimeText, the guilt summed into the plan's score by the
   severity of the law record 0's value), the accused pleads (cm_RunSceneParty, mode 4: guilty or not; a confession lowers
   the score by the liking of the accused for the judge). Without a plea of guilt and with more than two crimes and a sixth
   participant the accused is tortured (mode 1: the accuser decides; mode 2 picks the instrument of the seven, mode 3 the
   accused's answer; the plan's roll decides whether he confesses: texts 0x14ca .. 0x1522, the torture chamber scene).
   Then the judge and the assessors vote (0x1528 .. 0x152e); with fewer than two votes for guilt the accused goes free,
   else the judge picks the sentence (mode 5, gv_CheckSentence / gv_PassSentence, texts 0x152f .. 0x1531). On the host the
   accuser, the judge and the assessors get the fees (cm_SendMoveGoodsUnchecked, a third of the plan's rating each) and
   with the item 0x22e the accused's relations change. Every voice bank loaded is freed at the end. */

void cm_RunTrial(G28REC *m) {
  CRIME crime, other;
  AIPLAN plan;
  float factors[5];
  int crimeIds
      [32]; /* the indexes of the crimes in the state m->crimeState (ai_Crimes) */
  int groups
      [32]; /* per crime: how many of the same law it reads out, -1: read with another */
  int list[32]; /* the crimes' ids, -1 filled */
  char names[0x100];
  char buf[0x200]; /* a voice bank name, the sentence text */
  AICHAR *c0, *c1, *c2, *c3, *c4, *c5, *p;
  GMHEAD *head;
  struct MSXTRACK *sound;
  char *pathEnd, *end;
  float severity, sum;
  int ncrimes, nlist, plea, confessed, sel, scene, k, i, j, ev, ev2;
  struct SBSAMPLE *h;
  int votes, sentence, fee;
  struct SBBANK *bankTrial, *bankPlea, *bankV, *bankVerdict, *bank8, *bankF1,
      *bankF2, *bankT1, *bankT2, *bankT3, *bankT4, *bankE, *bank6;
  const CMTRIALLOG *log = cm_TrialLogOf(m->id);

  if (log == 0 || log->t.called)
    return;
  confessed = 0;
  scene = -1;
  sum = 0;
  sound = 0;
  bankT1 = 0;
  bankT2 = 0;
  bankT3 = 0;
  bankF1 = 0;
  bankF2 = 0;
  bankT4 = 0;
  factors[0] = 1.4f;
  factors[1] = 1.2f;
  factors[2] = 1.0f;
  factors[3] = 0.8f;
  factors[4] = 0.6f;
  {
    AIDEC dec;

    gv_GetTableRecord(0, &dec);
    k = max(min(dec.cur, 4), 0);
  }
  severity = factors[k];
  cm_SetViewEnabled(cm_TextBox, 0);
  cm_LoadEventScene("Gericht.ed3");
  plan.score = 0;
  plan.plea = 0;
  plan.amount = 1000.0f;
  plan.ids[0] = m->members[0];
  plan.ids[1] = m->members[1];
  plan.ids[2] = m->members[2];
  plan.ids[3] = m->members[3];
  plan.ids[4] = m->members[4];
  plan.b10 = 0xa;
  plan.crimes = 0;
  plan.rating2c = 0;
  plan.rating30 = 0;
  plan.rating34 = 0;
  plan.instrument = 0;
  plan.tries = 0;
  plan.answer = 0;
  plan.tortured = 0;
  plan.success = 0;
  plan.penalty = 0;
  plan.ids[5] = m->members[5];
  plan.mode = 0;
  ncrimes = log->ncrimes;
  plan.crimes = (unsigned char)ncrimes;
  c0 = gm_FindChar(m->members[0]);
  if (c0 == 0)
    return;
  c1 = gm_FindChar(m->members[1]);
  if (c1 == 0)
    return;
  c2 = gm_FindChar(m->members[2]);
  if (c2 == 0)
    return;
  c3 = gm_FindChar(m->members[3]);
  if (c3 == 0)
    return;
  c4 = gm_FindChar(m->members[4]);
  if (c4 == 0)
    return;
  c5 = gm_FindChar(m->members[5]);
  if (c5 == 0 && plan.crimes > 2 && m->members[5] != -1)
    return;
  if (cm_SkipEvents == 0)
    sound = msx_PlayAmbient("Athmos\\Athmo_sitzung.mp3", 0x40);
  if (cm_Random(2) != 0)
    cm_PlaySpecialTrack("cd2\\ArmerDelinquent.mp3");
  else
    cm_PlaySpecialTrack("cd2\\ImKerker.mp3");
  bankTrial = cm_LoadVoiceBank("ADDON\\PROZESS_NEU.sbf", 0);
  plan.rating2c = log->t.plan.rating2c;

  /* the figures of the court */
  sprintf(names, "%s ", (gm_CharNameRecord(c2->id))->name);
  end = names + strlen(names);
  sprintf(end, "%s ", (gm_CharNameRecord(c0->id))->name);
  end = names + strlen(names);
  sprintf(end, "%s ", (gm_CharNameRecord(c1->id))->name);
  end = names + strlen(names);
  sprintf(end, "%s ", (gm_CharNameRecord(c3->id))->name);
  end = names + strlen(names);
  sprintf(end, "%s", (gm_CharNameRecord(c4->id))->name);
  cm_StartEventArg("cutscenes\\prozess\\prozess-create2.esc", names);
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter.esc", "2");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "2");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "2");
  cm_WaitEvent(
      cm_StartEventArg("cutscenes\\prozess\\prozess-intro.esc", ""));

  /* the judge opens the session */
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc",
                   "");
  cm_SetViewEnabled(cm_TextBox, 1);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText(TXT_PROZESS_1 + 3);
  h = cm_PlayVoice(c2->id, bankTrial, "_PROZESS_NEU", 5);
  CM_WAIT_VOICE(h);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_PROZESS_1 + 4, c0->id, c1->id, c0->id);
  cm_WaitTicks(4);

  /* the accuser states the charge */
  ev = cm_StartEventArg("cutscenes\\prozess\\prozess-klaeger.esc", "1");
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_PROZESS_2, c1->id);
  h = cm_PlayVoice(c0->id, bankTrial, "_PROZESS_NEU", c1->sex == 1);
  CM_WAIT_VOICE(h);
  cm_WaitEvent(ev);

  /* the crimes, grouped by the law broken */
  memset(groups, 0, sizeof(groups));
  for (nlist = 0; nlist < ncrimes; nlist++)
    list[nlist] = log->crimes[nlist].id;
  for (i = nlist; i < 32; i++)
    list[i] = -1;
  for (i = 0; i < ncrimes; i++) {
    if (groups[i] == -1)
      continue;
    groups[i] = 1;
    crime = log->crimes[i];
    for (j = i + 1; j < ncrimes; j++) {
      if (groups[j] == -1)
        continue;
      other = log->crimes[j];
      if (crime.law == other.law) {
        groups[j] = -1;
        groups[i]++;
      }
    }
  }
  for (i = 0; i < ncrimes; i++) {
    char text[0x100];
    AIDEC dec;

    crime = log->crimes[i];
    gv_GetTableRecord(crime.law, &dec);
    k = groups[i];
    sum += dec.guilt * severity;
    if (k == -1)
      continue;
    ev = cm_StartEventArg("cutscenes\\prozess\\prozess-klaeger.esc", "1");
    gv_CrimeText(text, crime, k);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C$Z");
    io_PrintText((intptr_t)text);
    h = cm_PlayVoice(c0->id, bankTrial, "_PROZESS_GESETZ",
                     (unsigned char)dec.voice);
    CM_WAIT_VOICE(h);
    cm_Random(0x1e);
    io_PrintText((intptr_t)"$C");
    cm_WaitEvent(ev);
  }
  plan.score = sum;
  bankV = 0;

  /* the plea of the accused */
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc",
                   "");
  io_PrintText(TXT_PROZESS_3, c1->id, ncrimes);
  h = cm_PlayVoice(c2->id, bankTrial, "_PROZESS_NEU", (c1->sex != 0) + 2);
  CM_WAIT_VOICE(h);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  cm_StartEventArg("cutscenes\\prozess\\prozess-angeklagter.esc", "0");
  cm_SetViewEnabled(cm_TextBox, 0);
  cm_StartEventArg("cutscenes\\prozess\\prozess-angeklagter.esc", "1");
  plan.amount = log->t.plan.amount;
  plea = log->t.plan.plea;
  cm_SetViewEnabled(cm_TextBox, 1);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  if (plea == 1) {
    plan.mode = 4;
    plan.score = sum - gm_Liking(c1->id, c2->id, 1) * sum * 0.002f;
    plan.plea = plea;
    bankPlea = cm_LoadVoiceBank("PROZESS_3_SCHULDIG.sbf", 0);
    cm_QueueVoice(c1->id, bankPlea, "_PROZESS_3_SCHULDIG", 0, 0);
    io_PrintText(TXT_PROZESS_3 + 3, c1->id, TXT_PROZESS_3_SCHULDIG);
  } else {
    plan.mode = 4;
    plan.plea = 0;
    bankPlea = cm_LoadVoiceBank("PROZESS_3_NICHT_SCHULDIG.sbf", 0);
    cm_QueueVoice(c1->id, bankPlea, "_PROZESS_3_NICHT_SCHULDIG", 0, 0);
    io_PrintText(TXT_PROZESS_3 + 3, c1->id, TXT_PROZESS_3_UNSCHULDIG);
    if (log->t.asked)
      plan.mode = 1;
  }
  cm_WaitTicks(2);
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter.esc", "");

  /* the torture */
  if (plan.mode == 1) {
    plan.rating30 = log->t.plan.rating30;
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_PROZESS_4, c0->id, c1->id, plan.rating30);
    cm_WaitTicks(4);
    ev = cm_StartEventArg("cutscenes\\prozess\\prozess-folter-1.esc",
                          "");
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    cm_SetViewEnabled(cm_TextBox, 0);
    cm_WaitEvent(ev);
    k = log->t.torture;
    cm_SetViewEnabled(cm_TextBox, 1);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    if (k == 1) {
      j = cm_Random(6);
      k = cm_Random(6);
      bankF1 = cm_LoadVoiceBank("PROZESS_4_FOLTER_1.sbf", 0);
      bankF2 = cm_LoadVoiceBank("PROZESS_4_FOLTER_2.sbf", 0);
      cm_QueueVoice(c0->id, bankF1, "_PROZESS_4_FOLTER_1", j, 0x32);
      cm_QueueVoice(c0->id, bankF2, "_PROZESS_4_FOLTER_2", k, 0x12c);
      io_PrintText(TXT_PROZESS_4_YES);
      cm_WaitTicks(1);
      io_PrintText((intptr_t)"$C");
      ev = cm_StartEventArg("cutscenes\\prozess\\prozess-folter-3.esc",
                            "");
      plan.tortured = 1;
    } else {
      ev = cm_StartEventArg("cutscenes\\prozess\\prozess-folter-2.esc",
                            "");
      io_PrintText(TXT_PROZESS_4_NO);
      plan.tortured = 0;
    }
    cm_WaitTicks(4);
    cm_WaitEvent(ev);
    plan.success = 0;
    if (plan.tortured != 0) {
      char files[7][0x10] = {"dschraube.esc",  "stiefel.esc",    "peitsche.esc",
                             "brandeisen.esc", "eistropfer.esc", "kaefig.esc",
                             "streckbank.esc"};
      char instruments[7][0x20] = {"DAUMENSCHRAUBEN",
                                   "SPANISCHE_STIEFEL",
                                   "NEUNSCHWAENZIGE_PEITSCHE",
                                   "ESSE_UND_BRANDEISEN",
                                   "EISWASSERTROPFER",
                                   "HAENGENDER_KAEFIG",
                                   "STRECKBANK"};
      int texts[7] = {0x14ed, 0x14f2, 0x14f7, 0x14fc, 0x1501, 0x1506, 0x150b};
      char path[0x100];

      strcpy(path, "cutscenes\\prozess\\folter\\");
      pathEnd = path + strlen(path);
      p = gm_FindChar(m->members[5]);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText((intptr_t)"$C");
      plan.mode = 2;
      ev = cm_StartEventArg("cutscenes\\prozess\\prozess-klaeger.esc", "0");
      cm_SetViewEnabled(cm_TextBox, 0);
      cm_WaitEvent(ev);
      ev2 = cm_StartEventArg("cutscenes\\prozess\\prozess-klaeger.esc", "1");
      sel = log->t.sel;
      plan.instrument = max(min(sel, 6), 0);
      plan.tries = ai_PlanLevel(&plan);
      plan.answer = 0;
      sprintf(buf, "PROZESS_5_FOLTER2_%s.sbf", instruments[sel]);
      bankT1 = cm_LoadVoiceBank("PROZESS_5_FOLTER2_GESTEHEN.sbf", 0);
      bankT2 = cm_LoadVoiceBank(buf, 0);
      bankT3 = cm_LoadVoiceBank("PROZESS_5_FOLTER2_WEITER.sbf", 0);
      bankT4 = cm_LoadVoiceBank("PROZESS_5_FOLTER2_UNSCHULDSBETEUERUNG.sbf", 0);
      sprintf(buf, "_PROZESS_5_FOLTER2_%s", instruments[sel]);
      cm_SetViewEnabled(cm_TextBox, 1);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText((intptr_t)"$C");
      io_PrintText(TXT_PROZESS_5 + 3, c0->id, TXT_OBJ_DAUMENSCHRAUBEN_NAME + sel * 2);
      cm_WaitTicks(4);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText((intptr_t)"$C");
      cm_SetViewEnabled(cm_TextBox, 0);
      cm_WaitTicks(2);
      cm_WaitEvent(ev2);
      plan.mode = 3;
      cm_SetViewEnabled(cm_TextBox, 0);
      plan.answer = log->t.plan.answer;
      end = names + strlen(names);
      head = gm_CharNameRecord(p->id);
      if (head != 0)
        sprintf(end, " %s", head->name);
      else
        sprintf(end, " handwerker_MANN");
      scene = d3_CurrentScene;
      cm_LoadEventScene("ob_GEFAENGNIS_FOLTERKAMMER.ed3");
      cm_StartEventArg("cutscenes\\prozess\\folter-create.esc", names);
      cm_SetViewEnabled(cm_TextBox, 1);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText((intptr_t)"$C");
      io_PrintText(TXT_PROZESS_5_FOLTER1);
      h = cm_PlayVoice(c2->id, bankTrial, "_PROZESS_NEU", 4);
      CM_WAIT_VOICE(h);
      strcpy(pathEnd, files[sel]);
      cm_SetViewEnabled(cm_TextBox, 0);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText((intptr_t)"$C");
      ev = cm_StartEventArg(path, "");
      cm_WaitTicks(5);
      cm_SetViewEnabled(cm_TextBox, 1);
      d2_SetForm(cm_TextBox, 0);
      k = cm_Random(5);
      cm_QueueVoice(c0->id, bankT2, buf, k, 0x320);
      io_PrintText((intptr_t)"$C");
      io_PrintText(TXT_PROZESS_5_FOLTER2_KOMMANDOS, texts[sel] + k);
      cm_WaitTicks(5);
      cm_SetViewEnabled(cm_TextBox, 0);
      plan.success = log->t.plan.success;
      cm_WaitEvent(ev);
      cm_SetViewEnabled(cm_TextBox, 1);
      d2_SetForm(cm_TextBox, 0);
      if (plan.success == 0) {
        confessed = 0;
        k = cm_Random(6);
        cm_SetViewEnabled(cm_TextBox, 1);
        d2_SetForm(cm_TextBox, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_PROZESS_5_FOLTER2_UNSCHULDSBETEUERUNG + k);
        cm_QueueVoice(c1->id, bankT4, "_PROZESS_5_FOLTER2_UNSCHULDSBETEUERUNG",
                      k, 0x1f4);
        cm_WaitTicks(5);
      } else {
        k = cm_Random(10);
        cm_QueueVoice(c1->id, bankT1, "_PROZESS_5_FOLTER2_GESTEHEN", k, 0);
        cm_QueueVoice(c1->id, bankT3, "_PROZESS_5_FOLTER2_WEITER", 0, 0x1f4);
        cm_SetViewEnabled(cm_TextBox, 1);
        d2_SetForm(cm_TextBox, 0);
        io_PrintText((intptr_t)"$C");
        io_PrintText(TXT_PROZESS_5_FOLTER2_WEITER_OPFER_SPRUCH + k);
        io_PrintText((intptr_t)"$N");
        io_PrintText(TXT_PROZESS_5_FOLTER2_WEITER);
        cm_WaitTicks(4);
        confessed = 1;
      }
    }
    plan.mode = 4;
  }
  if (plan.tortured != 0) {
    cm_SetViewEnabled(cm_TextBox, 1);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    if (plan.success == 0) {
      io_PrintText(TXT_PROZESS_5_FOLTER3 + 1, c1->id, c0->id);
      plan.score *= 0.8f;
    } else {
      io_PrintText(TXT_PROZESS_5_FOLTER3, c1->id, c0->id);
      plan.score *= 1.1f;
    }
    cm_WaitTicks(4);
    ev = cm_StartEventArg("cutscenes\\prozess\\folterexit.esc", "");
    if (ev != 0)
      cm_WaitEvent(ev);
    if (cm_SkipEvents == 0 && scene != -1)
      d3if_SelectScene(scene, 0);
  }
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "1");
  cm_SetViewEnabled(cm_TextBox, 1);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  if (plan.tortured != 0) {
    bankV = cm_LoadVoiceBank("PROZESS_6_FOLTERERGEBNIS.sbf", 0);
    cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc",
                     "");
    if (confessed != 0) {
      cm_QueueVoice(c2->id, bankV, "_PROZESS_6_FOLTERERGEBNIS", 0, 100);
      io_PrintText(TXT_PROZESS_6_FOLTERERGEBNIS, c1->id,
                   TXT_PROZESS_6_FOLTERERGEBNIS + 1);
    } else {
      cm_QueueVoice(c2->id, bankV, "_PROZESS_6_FOLTERERGEBNIS", 1, 100);
      io_PrintText(TXT_PROZESS_6_FOLTERERGEBNIS, c1->id,
                   TXT_PROZESS_6_FOLTERERGEBNIS + 2);
    }
    cm_WaitTicks(4);
  }

  /* the vote of the judge and the assessors */
  bank6 = cm_LoadVoiceBank("PROZESS_6_ANKUENDIGUNG.sbf", 0);
  cm_QueueVoice(c2->id, bank6, "_PROZESS_6_ANKUENDIGUNG", 0, 0);
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc",
                   "");
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_PROZESS_6_ANKUENDIGUNG);
  cm_WaitTicks(4);
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "1");
  cm_SetViewEnabled(cm_TextBox, 0);
  cm_UnloadVoiceBank(bank6);
  bankE = cm_LoadVoiceBank("PROZESS_6_ABSTIMMUNG_ERGEBNISSE.sbf", 0);
  cm_StartEventArg("cutscenes\\prozess\\prozess-abstimmen-3.esc", "");
  cm_SetViewEnabled(cm_TextBox, 1);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_NICHTSPIELER, c2->id);
  cm_WaitTicks(2);
  votes = log->t.votes[0];
  cm_QueueVoice(c2->id, bankE, "_PROZESS_6_ABSTIMMUNG_ERGEBNISSE",
                cm_Random(3) + log->t.votes[0] * 3, 100);
  io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_ERGEBNISSE + votes);
  cm_WaitTicks(2);
  cm_StartEventArg("cutscenes\\prozess\\prozess-richter.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "1");
  cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "1");
  if (plan.ids[3] != -1) {
    AICHAR *assessor;
    int vote;

    vote = log->t.votes[1];
    cm_StartEventArg("cutscenes\\prozess\\prozess-abstimmen-1.esc",
                     "");
    d2_SetForm(cm_TextBox, 0);
    assessor = gm_FindChar(plan.ids[3]);
    io_PrintText((intptr_t)"$N");
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_NICHTSPIELER, assessor->id);
    cm_WaitTicks(2);
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_ERGEBNISSE + vote);
    cm_QueueVoice(c3->id, bankE, "_PROZESS_6_ABSTIMMUNG_ERGEBNISSE",
                  cm_Random(3) + vote * 3, 100);
    cm_WaitTicks(2);
    votes += vote;
    cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer1.esc", "2");
  }
  if (plan.ids[4] != -1) {
    AICHAR *assessor;
    int vote;

    vote = log->t.votes[2];
    cm_StartEventArg("cutscenes\\prozess\\prozess-abstimmen-2.esc",
                     "");
    d2_SetForm(cm_TextBox, 0);
    assessor = gm_FindChar(plan.ids[4]);
    io_PrintText((intptr_t)"$N");
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_NICHTSPIELER, assessor->id);
    cm_WaitTicks(2);
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_ERGEBNISSE + vote);
    cm_QueueVoice(c4->id, bankE, "_PROZESS_6_ABSTIMMUNG_ERGEBNISSE",
                  cm_Random(3) + vote * 3, 100);
    cm_WaitTicks(2);
    votes += vote;
    cm_StartEventArg("cutscenes\\prozess\\prozess-beisitzer2.esc", "2");
  }
  cm_UnloadVoiceBank(bankE);
  cm_UnloadVoiceBank(bankV);

  /* the verdict */
  bank8 = cm_LoadVoiceBank("PROZESS_8.sbf", 0);
  if ((unsigned)votes < 2) {
    bankVerdict = cm_LoadVoiceBank("PROZESS_7_SCHULDIG.sbf", 0);
    bankV = cm_LoadVoiceBank("PROZESS_7_STRAFEN.sbf", 0);
    plan.mode = 5;
    cm_StartEventArg("cutscenes\\prozess\\prozess-abstimmen-3.esc",
                     "");
    cm_StartEventArg("cutscenes\\prozess\\prozess-richter-reden.esc",
                     "");
    cm_SetViewEnabled(cm_TextBox, 0);
    sentence = log->t.sentence;
    cm_SetViewEnabled(cm_TextBox, 1);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_PROZESS_7_SCHULDIG, c1->id);
    io_PrintText(TXT_PROZESS_7_SCHULDIG + 1);
    /* @original the three verdict voices pass the sex test masked with & 1 (xor; cmp; sete; and reg,1), the other sex tests of this function do not */
    cm_QueueVoice(c2->id, bankVerdict, "_PROZESS_7_SCHULDIG",
                  (c1->sex == 1) & 1, 100);
    cm_QueueVoice(c2->id, bankVerdict, "_PROZESS_7_SCHULDIG", 2, 0xfa);
    cm_WaitTicks(3);
    gv_CheckSentence(c1, sentence);
    cm_SetViewEnabled(cm_TextBox, 1);
    d2_SetForm(cm_TextBox, 0);
    gv_SentenceText(c1, sentence, buf);
    io_PrintText((intptr_t)buf);
    cm_QueueVoice(c2->id, bankV, "_PROZESS_7_STRAFEN", sentence, 100);
    cm_QueueVoice(c2->id, bank8, "_PROZESS_8", (c1->sex == 1) & 1, 200);
    io_PrintText(TXT_PROZESS_7_SCHULDIG + 2);
    cm_WaitTicks(6);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_PROZESS_8, plan.rating2c, c1->id);
    cm_WaitTicks(4);
  } else {
    bankVerdict = cm_LoadVoiceBank("PROZESS_7_NICHT_SCHULDIG.sbf", 0);
    cm_QueueVoice(c2->id, bankVerdict, "_PROZESS_7_NICHT_SCHULDIG",
                  c1->sex == 1, 100);
    cm_QueueVoice(c2->id, bank8, "_PROZESS_8", ((c0->sex == 1) & 1) + 2, 200);
    cm_StartEventArg("cutscenes\\prozess\\prozess-abstimmen-3.esc",
                     "");
    cm_SetViewEnabled(cm_TextBox, 1);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_PROZESS_7_NICHT_SCHULDIG, c1->id);
    cm_WaitTicks(4);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_PROZESS_8, plan.rating2c, c0->id);
    cm_WaitTicks(4);
  }
  cm_FadeToBlack();
  cm_WaitEvent(
      cm_StartEventArg("cutscenes\\prozess\\prozess-ende.esc", ""));
  cm_WaitEvent(
      cm_StartEventArg("cutscenes\\prozess\\prozess-exit.esc", ""));
  if (sound != 0)
    msx_StopAmbient(sound);
  cm_EndSpecialTrack();
  snd_ClearQueue();
  if (bankTrial != 0)
    cm_UnloadVoiceBank(bankTrial);
  if (bankV != 0)
    cm_UnloadVoiceBank(bankV);
  if (bankVerdict != 0)
    cm_UnloadVoiceBank(bankVerdict);
  if (bank8 != 0)
    cm_UnloadVoiceBank(bank8);
  if (bankT1 != 0)
    cm_UnloadVoiceBank(bankT1);
  if (bankT2 != 0)
    cm_UnloadVoiceBank(bankT2);
  if (bankT3 != 0)
    cm_UnloadVoiceBank(bankT3);
  if (bankF1 != 0)
    cm_UnloadVoiceBank(bankF1);
  if (bankF2 != 0)
    cm_UnloadVoiceBank(bankF2);
  if (bankT4 != 0)
    cm_UnloadVoiceBank(
        bankF2); /* the original frees bankF2 a second time here, not bankT4 */
}

#define CUT_BOX()                                                              \
  d2_WinOpenSlider((d2_LastWindowPtr->w - 300) / 2 - 8, 8, 300, 0, 100, 0x75,  \
                   0x42,                                                       \
                   d2_LastWindow) /* the timer slider of a cutscene dialog */
#define CM_ASK_YESNO(r, yes, no)                                               \
  while (sv_RunFrame(cm_TrialAskPlayer, cm_DialogFrameFlags) != 0) {           \
    if (cm_DialogTimer(dlg, 0, 0) == 0)                                        \
      sv_PopRequest = 1;                                                       \
    else if (d2_ClickId != -1) {                                             \
      sv_PopRequest = 1;                                                       \
      if (d2_ClickId == 1) {                                                   \
        (r)->session.answer = (yes);                                           \
        (r)->session.click = 1;                                                \
      } else if (d2_ClickId == D2CLICK_TEXT) {                                 \
        (r)->session.answer = (no);                                            \
        (r)->session.click = 1;                                                \
      }                                                                        \
    }                                                                          \
  }

/* 0x4dd960, the trial's member callback for the player's character (cm_RunSceneParty, scene kind 2): r is the member's record,
   m the trial's plan (cm_RunTrial). By m->mode the player, when he is the one asked, answers in a dialog ("cutscenes\prozess",
   "cutscenes\folterwahl") before the timer slider runs out (cm_DialogTimer, 1500 ms); the answer goes to r->session.answer:
   0 the accused's plea (ids[1], text 0x14bc: 1 guilty; his worth as the amount), 1 the accuser on the torture (ids[0], 0x14cb),
   2 the accuser's pick of three instruments in random order (0x14db / 0x14dc with their prices by the two worths), 3 the
   torturer's mercy (ids[5], 0x14e3; giving in raises his relation to the accuser by 0x23), 4 the vote of the judge or an
   assessor (ids[2] .. ids[4], 0x1529 ..), 5 the judge's sentence of three by the plan's rank (0x1532 / 0x1533, the ones
   gv_CheckSentence refuses disabled), 6 the accused's confession (0x1512). Without a click the default stays.
   The port's: a dialog only, of the trial's shared run (cm_AskTrial): a click sets r->session.click, and the
   torturer's mercy raises his relation at the run's end (cm_ResolveTrial), where the original sent it from here */

void cm_TrialAskPlayer(CMCUTINFO *r, void *ctx) {
  AIPLAN *m = ctx;
  char prices[7] = {8, 10, 12, 15, 18, 21, 24};
  int btn[7]; /* the instrument buttons */
  int order[7];
  int sel[3]; /* the sentence buttons */
  /* @original c's initializer emits no code; it moves c's first reference, which VC6's tie key for
     the two gm_GetWorth calls of mode 2 follows: the original calls c's first (without it accused's) */
  AICHAR *c = 0, *accused;
  int view, dlg, rank, obj, i, k, t, sum;

  r->session.answer = -1;
  for (i = 0; i < 7; i++)
    btn[i] = -1;
  c = gm_FindChar(r->playerId);
  accused = gm_FindChar(m->ids[1]);
  switch (m->mode) {
  case 0:
    if (r->playerId != m->ids[1])
      return;
    r->session.amount = (float)accused->v024 + accused->f01c;
    view = d2_OpenForm(0, 0, "cutscenes\\prozess");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_3 + 2, c->id);
    d2_ClickId = -1;
    r->session.answer = 0;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    CM_ASK_YESNO(r, 0, 1)
    d2_CloseView(view);
    return;
  case 1:
    if (r->playerId != m->ids[0])
      return;
    view = d2_OpenForm(0, 0, "cutscenes\\prozess");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_4 + 1, c->id, accused->id);
    d2_ClickId = -1;
    r->session.answer = 0;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    CM_ASK_YESNO(r, 0, 1)
    d2_CloseView(view);
    return;
  case 2:
    if (r->playerId != m->ids[0])
      return;
    gm_Shuffled(7, order);
    sum = (gm_GetWorth(c->id) + gm_GetWorth(accused->id)) / 2000;
    view = d2_OpenForm(0, 0, "cutscenes\\folterwahl");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_5 + 1, c->id);
    for (i = 0; i < 3; i++) {
      k = order[i];
      t = io_PrintText(TXT_PROZESS_5 + 2, k * 2 + TXT_OBJ_DAUMENSCHRAUBEN_NAME,
                       (unsigned char)prices[k] * sum);
      btn[i] = d2_GetWinObj(view, 0, t);
    }
    d2_ClickId = -1;
    r->session.answer = order[cm_Random(3)];
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    while (sv_RunFrame(cm_TrialAskPlayer, cm_DialogFrameFlags) != 0) {
      if (cm_DialogTimer(dlg, 0, 0) == 0)
        sv_PopRequest = 1;
      else if (d2_ClickId != -1) {
        for (i = 0; i < 3; i++)
          if (d2_PointerObj == btn[i]) {
            r->session.answer = order[i];
            r->session.click = 1;
            sv_PopRequest = 1;
            break;
          }
      }
    }
    d2_CloseView(view);
    return;
  case 3:
    if (r->playerId != m->ids[5])
      return;
    view = d2_OpenForm(0, 0, "cutscenes\\folterwahl");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_5_FOLTER0 + 2, c->id, accused->id, accused->id);
    d2_ClickId = -1;
    r->session.answer = 0;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    while (sv_RunFrame(cm_TrialAskPlayer, cm_DialogFrameFlags) != 0) {
      if (cm_DialogTimer(dlg, 0, 0) == 0)
        sv_PopRequest = 1;
      else if (d2_ClickId != -1) {
        sv_PopRequest = 1;
        if (d2_ClickId == 1) {
          r->session.answer = 0;
          r->session.click = 1;
        } else if (d2_ClickId == D2CLICK_TEXT) {
          r->session.answer = 1;
          r->session.click = 1;
        }
      }
    }
    d2_CloseView(view);
    return;
  case 6:
    if (r->playerId != m->ids[1])
      return;
    view = d2_OpenForm(0, 0, "cutscenes\\prozess");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_5_FOLTER2_WEITER + 2, c->id);
    d2_ClickId = -1;
    r->session.answer = 0;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    CM_ASK_YESNO(r, 1, 0)
    d2_CloseView(view);
    return;
  case 4:
    t = r->playerId;
    if (t != m->ids[2] && t != m->ids[3] && t != m->ids[4])
      return;
    view = d2_OpenForm(0, 0, "cutscenes\\prozess");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_SPIELER, c->id);
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_SPIELER + 1);
    io_PrintText(TXT_PROZESS_6_ABSTIMMUNG_SPIELER + 2);
    d2_ClickId = -1;
    r->session.answer = 1;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    CM_ASK_YESNO(r, 1, 0)
    d2_CloseView(view);
    return;
  case 5:
    if (r->playerId != m->ids[2])
      return;
    sel[0] = -1;
    sel[1] = -1;
    sel[2] = -1;
    rank = ai_PlanRank(m);
    view = d2_OpenForm(0, 0, "cutscenes\\prozess");
    d2_PlaceMainWindow(view, 3);
    d2_SetForm(view, 0);
    io_PrintText(TXT_PROZESS_7_SCHULDIG + 3, c->id);
    for (i = 0; i < 3; i++) {
      obj =
          d2_GetWinObj(view, 0,
                       io_PrintText(TXT_PROZESS_7_SCHULDIG + 4,
                                    rank * 3 + TXT_PROZESS_7_STRAFEN + i * 3));
      sel[i] = obj;
      if (gv_CheckSentence(accused, i + rank) != 0)
        d2_SetObjEnabled(obj, 0);
    }
    if (sel[1] != -1)
      r->session.answer = rank + 1;
    else if (cm_Random(2) != 0)
      r->session.answer = rank + 2;
    else
      r->session.answer = rank;
    d2_ClickId = -1;
    dlg = CUT_BOX();
    cm_DialogTimer(dlg, 0x5dc, 1);
    while (sv_RunFrame(cm_TrialAskPlayer, cm_DialogFrameFlags) != 0) {
      if (cm_DialogTimer(dlg, 0, 0) == 0)
        sv_PopRequest = 1;
      else if (d2_ClickId != -1) {
        sv_PopRequest = 1;
        r->session.click = 1;
        if (d2_PointerObj == sel[0])
          r->session.answer = rank;
        else if (d2_PointerObj == sel[1])
          r->session.answer = rank + 1;
        else if (d2_PointerObj == sel[2])
          r->session.answer = rank + 2;
        else
          r->session.click = 0;
      }
    }
    d2_CloseView(view);
    return;
  }
}
/* 0x4de340, the trial's ask-AI callback (cm_RunTrial's scene party, scene kind 2; the plan m, the member's record r): when
   r->playerId is the one the plan asks, the character answers its mode 0 .. 6 by the decision functions 0x494020 ..
   0x4946c0 and the answer goes to r->session.answer (mode 0 the plea's amount into r->session.amount too).
   The port's: the torturer's mercy raises his relation at the trial run's end (cm_ResolveTrial), not here */

void cm_TrialAskAI(CMCUTINFO *r, void *ctx) {
  AIPLAN *m = ctx;
  AICHAR *c;
  int id, res;

  r->session.answer = -1;
  switch (m->mode) {
  case 0:
    if (r->playerId != m->ids[1])
      return;
    c = gm_FindChar(m->ids[1]);
    r->session.amount = (float)c->v024 + c->f01c;
    r->session.answer = ai_PlanWorth(m);
    return;
  case 1:
    if (r->playerId != m->ids[0])
      return;
    r->session.answer = ai_DecideTorture(m);
    return;
  case 2:
    if (r->playerId != m->ids[0])
      return;
    r->session.answer = ai_DecideTortureInstrument(m);
    return;
  case 3:
    if (r->playerId != m->ids[5])
      return;
    r->session.answer = ai_DecideTortureMercy(m);
    return;
  case 6:
    if (r->playerId != m->ids[1])
      return;
    r->session.answer = util_Random(2);
    return;
  case 4:
    id = r->playerId;
    if (id != m->ids[2] && id != m->ids[3] && id != m->ids[4])
      return;
    c = gm_FindChar(cm_CutChar->netId);
    r->session.answer = ai_DecideAcquittal(c, m);
    return;
  case 5:
    if (r->playerId != m->ids[2])
      return;
    c = gm_FindChar(m->ids[2]);
    r->session.answer = ai_DecideSentence(c, m);
    return;
  }
}
static int cm_Alive(const AICHAR *c) { return c != 0 && c->kind != AICHAR_DEAD && c->health > 0; }

/* whether the trial goes on: the accuser, the accused, the judge and the assessors living, and the torturer when
   he may be needed (cm_RunTrial gives up without one of them, as cm_CheckTrial calls it off before) */
static int cm_TrialGoesOn(const G28REC *p, const CMTRIALRUN *t) {
  int i;

  for (i = 0; i < 5; i++)
    if (!cm_Alive(gm_FindChar(p->members[i])))
      return 0;
  return p->members[5] == -1 || t->plan.crimes <= 2 || t->plan.mode > CM_TRIAL_MERCY ||
         cm_Alive(gm_FindChar(p->members[5]));
}

/* cm_RunTrial's start: the plan, the crimes' guilt by the law record 0's severity */
static void cm_OpenTrial(G28REC *p) {
  static const float factors[5] = {1.4f, 1.2f, 1.0f, 0.8f, 0.6f};
  CMTRIALRUN *t = cm_TrialOf(p);
  int crimeIds[32];
  AIDEC dec;
  float severity, sum = 0;
  int i, n;

  memset(t, 0, sizeof(*t));
  gv_GetTableRecord(0, &dec);
  severity = factors[max(min(dec.cur, 4), 0)];
  t->plan.amount = 1000.0f;
  for (i = 0; i < 6; i++)
    t->plan.ids[i] = p->members[i];
  t->plan.b10 = 0xa;
  n = gv_FindCrimesByState(p->crimeState, crimeIds);
  t->plan.crimes = (unsigned char)n;
  for (i = 0; i < n; i++) {
    gv_GetTableRecord(ai_Crimes[crimeIds[i]].law, &dec);
    sum += dec.guilt * severity;
  }
  t->plan.score = t->sum = sum;
  t->votes[0] = t->votes[1] = t->votes[2] = t->sentence = -1;
  t->called = !cm_TrialGoesOn(p, t);
  if (!t->called)
    t->plan.rating2c = ai_WealthRating(gm_FindChar(p->members[0]), gm_FindChar(p->members[1]));
}

/* the answer slots a phase of the trial asks */
static unsigned cm_TrialSlots(const G28REC *p, int phase) {
  switch (phase) {
  case CM_TRIAL_PLEA:
    return 1u << 1;
  case CM_TRIAL_TORTURE:
  case CM_TRIAL_INSTRUMENT:
    return 1u << 0;
  case CM_TRIAL_MERCY:
    return 1u << 5;
  case CM_TRIAL_VOTE:
    return (1u << 2) | (p->members[3] != -1 ? 1u << 3 : 0) | (p->members[4] != -1 ? 1u << 4 : 0);
  }
  return 1u << 2;
}

/* the dialog's answer when its time ran out (cm_TrialAskPlayer): the instrument's, one of the three it offered at
   random, is the party's draw of the seven */
static int cm_TrialDefault(const AIPLAN *plan, int phase) {
  switch (phase) {
  case CM_TRIAL_INSTRUMENT:
    return cm_Random(7);
  case CM_TRIAL_VOTE:
    return 1;
  case CM_TRIAL_SENTENCE:
    return ai_PlanRank((AIPLAN *)plan) + 1;
  }
  return 0;
}
/* an answer a player's dialog can give */
static int cm_TrialValid(const AIPLAN *plan, int phase, int a) {
  int rank;

  if (phase == CM_TRIAL_INSTRUMENT)
    return a >= 0 && a < 7;
  if (phase == CM_TRIAL_SENTENCE) {
    rank = ai_PlanRank((AIPLAN *)plan);
    return a >= rank && a <= rank + 2;
  }
  return a == 0 || a == 1;
}
/* the answer of the member in the slot to the open phase: a human's, his dialog's default without one; a
   computer's, and a human's whose player left (cm_HostAnswers), the trial's ask-AI callback's */
static int cm_TrialAnswer(const G28REC *p, const CMPARTYRUN *r, CMTRIALRUN *t, int slot) {
  AICHAR *c = gm_FindChar(p->members[slot]), *cut;
  CMCUTINFO ci;
  int a;

  if ((r->asked >> slot & 1) && (a = r->answers[slot]) != CM_NO_ANSWER && cm_TrialValid(&t->plan, r->phase, a))
    return a;
  if (c == 0 || cm_HumanPlaying(c))
    return cm_TrialDefault(&t->plan, r->phase);
  memset(&ci, 0, sizeof(ci));
  ci.playerId = c->netId;
  cut = cm_CutChar;
  cm_CutChar = c;
  t->plan.mode = r->phase;
  cm_TrialAskAI(&ci, &t->plan);
  cm_CutChar = cut;
  return ci.session.answer;
}

/* the open phase of the trial is due: its answers taken as cm_RunTrial takes them from its scene party */
static int cm_NextTrial(G28REC *p, CMPARTYRUN *r) {
  CMTRIALRUN *t = cm_TrialOf(p);
  AIPLAN *plan = &t->plan;
  AICHAR *c1 = gm_FindChar(p->members[1]), *c2 = gm_FindChar(p->members[2]);
  int a, votes;

  if (t->called)
    return 0;
  if (!cm_TrialGoesOn(p, t)) {
    t->called = 1;
    netsum_Trace("party %d: the trial is called off in phase %d, a member died or is gone", p->id, r->phase);
    return 0;
  }
  switch (r->phase) {
  case CM_TRIAL_PLEA:
    a = cm_TrialAnswer(p, r, t, 1);
    plan->amount = (float)c1->v024 + c1->f01c;
    plan->mode = CM_TRIAL_VOTE;
    plan->plea = a == 1;
    if (a == 1)
      plan->score = t->sum - gm_Liking(c1->id, c2->id, 1) * t->sum * 0.002f;
    else if (gm_FindChar(p->members[5]) != 0 && plan->crimes > 2) {
      plan->mode = CM_TRIAL_TORTURE;
      plan->rating30 = ai_WealthRatingHalf(gm_FindChar(p->members[0]), c1);
      t->asked = 1;
    }
    break;
  case CM_TRIAL_TORTURE:
    t->torture = cm_TrialAnswer(p, r, t, 0);
    plan->tortured = t->torture == 1;
    plan->success = 0;
    plan->mode = plan->tortured ? CM_TRIAL_INSTRUMENT : CM_TRIAL_VOTE;
    break;
  case CM_TRIAL_INSTRUMENT:
    t->sel = cm_TrialAnswer(p, r, t, 0) & 0xf;
    plan->instrument = max(min(t->sel, 6), 0);
    plan->tries = ai_PlanLevel(plan);
    plan->answer = 0;
    plan->mode = CM_TRIAL_MERCY;
    break;
  case CM_TRIAL_MERCY:
    plan->answer = cm_TrialAnswer(p, r, t, 5);
    ai_PlanRollTries(plan);
    plan->score *= plan->success == 0 ? 0.8f : 1.1f;
    plan->mode = CM_TRIAL_VOTE;
    break;
  case CM_TRIAL_VOTE:
    t->votes[0] = cm_TrialAnswer(p, r, t, 2);
    votes = t->votes[0];
    if (p->members[3] != -1)
      votes += t->votes[1] = cm_TrialAnswer(p, r, t, 3);
    if (p->members[4] != -1)
      votes += t->votes[2] = cm_TrialAnswer(p, r, t, 4);
    netsum_Trace("party %d: the trial's votes %d %d %d", p->id, t->votes[0], t->votes[1], t->votes[2]);
    if ((unsigned)votes >= 2)
      return 0;
    plan->mode = CM_TRIAL_SENTENCE;
    break;
  case CM_TRIAL_SENTENCE:
    t->sentence = cm_TrialAnswer(p, r, t, 2);
    netsum_Trace("party %d: the trial's sentence %d", p->id, t->sentence);
    return 0;
  }
  r->phase = plan->mode;
  return 1;
}

/* the trial's bookings at its end, as cm_RunTrial's host sent them: the crimes retired, the torture's fees and the
   torturer's mercy, the sentence or the acquittal with their fees, the torture's health loss and the necromancer
   robe's relations */
static void cm_ResolveTrial(G28REC *m) {
  CMTRIALRUN *t = cm_TrialOf(m);
  CMTRIALLOG *log = &cm_TrialLogs[cm_TrialLogNext];
  AICHAR *c0, *c1, *c2, *c3, *c4, *c5;
  int crimeIds[32], list[32];
  int i, n, fee;
  AIPLAYERREC *fin;

  cm_TrialLogNext = (cm_TrialLogNext + 1) % 4;
  log->party = m->id;
  log->t = *t;
  n = gv_FindCrimesByState(m->crimeState, crimeIds);
  log->ncrimes = n;
  for (i = 0; i < n; i++) {
    log->crimes[i] = ai_Crimes[crimeIds[i]];
    list[i] = ai_Crimes[crimeIds[i]].id;
  }
  if (t->called)
    return;
  c0 = gm_FindChar(m->members[0]);
  c1 = gm_FindChar(m->members[1]);
  c2 = gm_FindChar(m->members[2]);
  c3 = gm_FindChar(m->members[3]);
  c4 = gm_FindChar(m->members[4]);
  c5 = gm_FindChar(m->members[5]);
  gv_RetireCrimeIds(c1->netId, n, list);
  if (t->plan.tortured != 0) {
    fee = t->plan.rating30 / 3;
    cm_SendMoveGoodsUnchecked(c2->netId, c0->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c3->netId, c0->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c4->netId, c0->netId, ai_TownSlot, fee);
    if (t->plan.answer == 1 && c5 != 0)
      cm_SendRelations(c5->netId, c1->netId, 0x23, 1);
  }
  if (t->sentence != -1) {
    if ((unsigned)t->sentence >= 4 && c0->kind == AICHAR_PLAYER && c1->officeKind != 0)
      ai_CountMissionEvent(c0, 0x13);
    if (c1->officeKind != 0 && (t->sentence == 4 || t->sentence == 6 || t->sentence == 8) &&
        (fin = gm_PlayerRecord(c0)) != 0)
      fin->officeSentences++;
    gv_PassSentence(c1, t->sentence, c2, c3, c4);
    fee = t->plan.rating2c / 3;
    cm_SendMoveGoodsUnchecked(c2->netId, c1->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c3->netId, c1->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c4->netId, c1->netId, ai_TownSlot, fee);
  } else {
    fee = t->plan.rating2c / 3;
    cm_SendMoveGoodsUnchecked(c2->netId, c0->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c3->netId, c0->netId, ai_TownSlot, fee);
    cm_SendMoveGoodsUnchecked(c4->netId, c0->netId, ai_TownSlot, fee);
  }
  if (t->plan.tortured != 0 && t->plan.penalty < 0.0f)
    gm_AddHealth(c1->id, (int)t->plan.penalty);
  if (ai_InventoryHas(c1, ob_NEKROMANTENROBE) != 0) {
    cm_SendRelations(c1->netId, c2->netId, -26, 1);
    cm_SendRelations(c0->netId, c2->netId, 26, 1);
    cm_SendRelations(c1->netId, c3->netId, -26, 1);
    cm_SendRelations(c0->netId, c3->netId, 26, 1);
    cm_SendRelations(c1->netId, c4->netId, -26, 1);
    cm_SendRelations(c0->netId, c4->netId, 26, 1);
  }
}

/* the test player clicks the first button: pleads, spares and votes as it offers them first, picks the first
   instrument and the mildest sentence */
static int cm_TrialFirstButton(AIPLAN *plan, int phase) {
  if (phase == CM_TRIAL_VOTE)
    return 1;
  if (phase == CM_TRIAL_SENTENCE)
    return ai_PlanRank(plan);
  return 0;
}

/* the trial's question of the open phase, on the machine of a player it asks: his answer, else only that he is done
   (the default counts) */
static void cm_AskTrial(G28REC *p) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];
  CMTRIALRUN t = *cm_TrialOf(p);
  AICHAR *me = &ai_Chars[ai_PlayerId];
  CMCUTINFO ci;
  int id = p->id, slot;

  for (slot = 0; slot < 6 && ((r->asked >> slot & 1) == 0 || p->members[slot] != me->netId); slot++)
    ;
  if (slot == 6)
    return;
  memset(&ci, 0, sizeof(ci));
  ci.playerId = me->netId;
  t.plan.mode = r->phase;
  if (tp_ClicksCutscene()) {
    ci.session.answer = cm_TrialFirstButton(&t.plan, r->phase);
    ci.session.click = 1;
  } else {
    if (!cm_QuestionBegin(id))
      return;
    cm_TrialAskPlayer(&ci, &t.plan);
    if (!cm_QuestionOpen())
      return;
    cm_QuestionEnd();
  }
  if (ci.session.click != 0)
    cm_SendPartyInput(p, slot, ci.session.answer, -1, slot);
  else
    cm_SendPartyInput(p, CM_NO_SLOT, 0, 0, slot);
}

/* the port's: a duel's shared run (cm_SharedKinds[CM_PARTY_DUEL]). Its phases are cm_RunDuel's questions: 0 whether
   each duellist cheats (cm_DuelRoundDialog), then up to three rounds (cm_DuelChooseRound). What they bring, the shots
   and the rolls, is settled at the phase's end with the run's generator, a turn after the other in cm_RunDuel's order,
   each shot in its turn (the original's landed when its animation reached it); the bookings come as it goes (the hits)
   and at its end (cm_ResolveDuel). Its cutscene shows each phase as it is settled and asks the next in it */
#define CM_DUEL_ROUNDS 3
enum { CM_DUEL_MISS = -1, CM_DUEL_SKIPPED = -2 };
/* a shot's outcome: CM_DUEL_MISS, the damage of a hit, or CM_DUEL_SANK + the damage of a hit that downed the target */
#define CM_DUEL_SANK 0x1000
typedef struct CMDUELRUN {
  int v024[2];                      /* the duellists' life offsets, as cm_RunDuel's copies take the hits */
  int score[2];                     /* cm_DuelScore: the damage each took, a byte */
  int cheat[2];                     /* 1: cheated (cm_RunDuel's hita / hitb) */
  int cheatShot[2];                 /* the cheater's second's shot, CM_DUEL_SKIPPED none */
  int pick[CM_DUEL_ROUNDS][2];      /* the rounds' choices: 2 insult, 3 roll, 4 shot */
  int turn[CM_DUEL_ROUNDS][2];      /* their outcomes: a shot's, an insult's or a roll's 1 won / 0 lost, or skipped */
  int rounds;                       /* the rounds run */
  int over;                         /* cm_DuelOver: one sank */
  int called;                       /* 1: called off, nothing booked */
  int loser;                        /* the one down, -1 none (a draw) */
} CMDUELRUN;
_Static_assert(sizeof(CMDUELRUN) <= CM_RUN_STATE_WORDS * sizeof(int), "CMPARTYRUN.state");

static CMDUELRUN *cm_DuelOf(const G28REC *p) { return (CMDUELRUN *)cm_PartyRuns[p - cm_Parties_arr].state; }

/* the duel's outcome for its cutscene (cm_RunDuel), settled in place at its end; office: the loser held one */
typedef struct CMDUELLOG {
  int party; /* -1 none */
  int office;
  CMDUELRUN d;
} CMDUELLOG;
static CMDUELLOG cm_DuelLogs[4] = {{-1}, {-1}, {-1}, {-1}};
static int cm_DuelLogNext;

static const CMDUELLOG *cm_DuelLogOf(int party) {
  int i;

  for (i = 0; i < 4; i++)
    if (cm_DuelLogs[i].party == party)
      return &cm_DuelLogs[i];
  return 0;
}
#define CM_MS_TICKS(ms) (((ms) + TB_TICK_MS - 1) / TB_TICK_MS)
/* the duel's dialogs' time: cm_DialogTimer(dlg, cm_SceneDuration * 0x4b) with the cutscenes' cm_SceneDuration 10 */
#define CM_DUEL_TICKS (10 * 0x4b)
/* the scene before a phase's question as cm_RunDuel plays it, in cm_SceneTick's periods unless noted: the intro's
   three voices (sprache_german\addon\duell_neu.sbf: 4.11, 7.98 and 7.15 s) each waited out in steps of up to 2
   periods, then 4; the cheats 6; a round each turn's waits in cm_DuelRound (a shot or an insult 2 + 4, a roll 4)
   and the doctor's 5 when both won theirs. A phase's deadline adds it, so that its question gets the dialog's whole
   time after the scene showed what came before */
#define CM_DUEL_INTRO_TICKS (CM_MS_TICKS(4110 + 7980 + 7150) + (3 * 2 + 4) * CM_SCENE_TICK_TICKS)

static unsigned cm_DuelSceneTicks(const CMDUELRUN *d, int phase) {
  int i = phase - 2, s, n = 0, won[2];

  if (phase == 0)
    return CM_DUEL_INTRO_TICKS;
  if (phase == 1)
    return 6 * CM_SCENE_TICK_TICKS;
  for (s = 0; s < 2; s++) {
    won[s] = (d->pick[i][s] == 2 || d->pick[i][s] == 3) && d->turn[i][s] == 1;
    if (d->turn[i][s] != CM_DUEL_SKIPPED)
      n += d->pick[i][s] == 3 ? 4 : 6;
  }
  if (won[0] && won[1])
    n += 5;
  return (unsigned)n * CM_SCENE_TICK_TICKS;
}

/* the duel's cutscene: the shared run as it shows it, the run's state while it is open, its log after its end, and
   the outcome of the turn it shows, by side (cm_DuelRound, cm_DuelShotAction) */
static CMDUELLOG cm_DuelShownLog;
static const CMDUELLOG *cm_DuelShown = &cm_DuelShownLog;
static int cm_DuelShownRound;
static int cm_DuelShownShot[2]; /* the outcome of each side's shot queued last */
static int cm_DuelSide(const AICHAR *c) { return c == cm_DuelLeftPtr ? 0 : 1; }

/* cm_DuelShown brought up to date: the phases of the duel id settled so far, all once it ended; -1 when it is
   neither open nor logged (cm_DuelShown as it was) */
static int cm_DuelSettled(int id) {
  G28REC *p = cm_PartyById(id);
  const CMDUELLOG *log;

  if (p != 0 && cm_RunStillOpen(p, id)) {
    cm_DuelShownLog.party = id;
    cm_DuelShownLog.office = 0;
    cm_DuelShownLog.d = *cm_DuelOf(p);
    return cm_PartyRuns[p - cm_Parties_arr].phase;
  }
  if ((log = cm_DuelLogOf(id)) == 0)
    return -1;
  cm_DuelShownLog = *log;
  return CM_DUEL_ROUNDS + 1;
}

/* the original's question of the duel's phase k in its scene (cm_RunSceneParty), on the machine of a duellist it
   asks while that phase is open: his pick (the dialog's default when its time ran out); then the scene runs on until
   the phase is settled. The shared run waits for no scene: a phase that ends closes its question (cm_CloseQuestion),
   and a scene behind it shows what was settled */
static void cm_DuelAskInScene(int id, int k) {
  G28REC *p = cm_PartyById(id);
  const CMPARTYRUN *r;
  AICHAR *me = &ai_Chars[ai_PlayerId], *cut;
  CMCUTINFO ci;
  int slot, runs, settled;

  if (p != 0 && cm_RunStillOpen(p, id) && (r = &cm_PartyRuns[p - cm_Parties_arr])->phase == k) {
    for (slot = 0; slot < 2 && (((r->asked & ~r->answered) >> slot & 1) == 0 || p->members[slot] != me->netId);
         slot++)
      ;
    if (slot < 2) {
      netsum_Trace("duel: party %d asks phase %d here at tick %u", id, k, tb_GameTicks);
      memset(&ci, 0, sizeof(ci));
      ci.playerId = me->netId;
      if (tp_ClicksCutscene())
        ci.duel.round = k == 0 ? 1 : 4; /* the test player cheats, then shoots */
      else if (cm_QuestionBegin(id)) {
        cut = cm_CutChar;
        runs = cm_ScenePartyRuns;
        cm_CutChar = me;
        cm_ScenePartyRuns = k;
        cm_SceneDeadline = cm_SceneTicks + cm_SceneDuration;
        cm_SceneTimedOut = 0;
        cm_DuelAskPlayer(&ci, k == 0 ? 0 : p);
        cm_CutChar = cut;
        cm_ScenePartyRuns = runs;
        if (cm_QuestionOpen())
          cm_QuestionEnd();
        else
          slot = 2;
      } else
        slot = 2;
      if (slot < 2)
        cm_SendPartyInput(p, slot, ci.duel.round, -1, slot);
    }
  }
  while ((settled = cm_DuelSettled(id)) >= 0 && settled <= k) {
    cm_UpdateDamagePops();
    cm_ShowPartyTexts(cm_CurrentFight);
    if (sv_RunFrame(0, cm_DialogFrameFlags | 0x8000) == 0)
      break;
  }
}

/* 0x4de4b0, the sink-to-ground action's callback (cm_DuelSinkDown): a blood puddle "ub_Blutlache" turned at random at
   the character's place, as cm_FallDownAction without the sound */

void cm_SinkDownAction(CHACTION *a) {
  D3VECTOR rot;
  D3OBJECT *b;

  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  rot.y = cm_Random(0x168) * 3.14159274f * 0.005555555555555556;
  b = d3_CreateObject(0, &a->ch->obj->pos, &rot, "ub_Blutlache");
  d3t_PlayAnim(b, "sonstiges\\ub_Blutlache.baf", 0x12);
}
/* 0x4de530, a fighter whose life (0x4fc8e0) is under 0.2 sinks to the ground ("bewegung/zu_boden_sinken"): 1.
   The port's: whether he sinks is the duel's shared run's (cm_DuelShot), dmg its logged shot. @original the check
   came before the shot's damage: the hit that took him under 0.2 did not down him, the next shot at him did, a miss
   too, its damage not taken */

int cm_DuelSinkDown(AICHAR *c, int dmg) {
  AICHAR *ch = c;
  CHACTION *o;

  if (dmg >= CM_DUEL_SANK) {
    d3t_CreateBlood(ch->scene->obj, 0x40, 0.25f, 0.1f, 0.14f, 55.0f);
    ch_StopActions(ch->scene);
    o = ch_AddActionCB(ch->scene, cm_SinkDownAction, 0x12, 0x36, 1);
    strcpy(o->u.name, "bewegung/zu_boden_sinken");
    ch->scene->obj->kind = 0;
    cm_DuelOver = 1;
    return 1;
  }
  return 0;
}
/* 0x4de5e0, starts the duel's variant order: gm_Shuffled (0x505ca0) fills cm_VariantsDuel with 0 .. n - 1, the count and
   the cursor are set */

void cm_DuelInitVariants(int n) {
  gm_Shuffled(n, cm_VariantsDuel);
  cm_DuelVariantCount = n;
  cm_DuelVariantPos = 0;
}
/* 0x4de610, the next duel variant: the cursor's entry of cm_VariantsDuel modulo n, the cursor advanced */

int cm_DuelVariant(int n) {
  int i, r;

  i = cm_DuelVariantPos % cm_DuelVariantCount;
  r = cm_VariantsDuel[i] % n;
  cm_DuelVariantPos = cm_DuelVariantPos + 1;
  return r;
}
/* 0x4de640, the pistol shot of a duel (the action cm_DuelRound queues: a->shot.shooter shoots at a->shot.target): the hit
   chance gm_GetSkill(shooter, 3) * 0.8 (* 1.5 with the item 0x16f, * 0.66 for the fighter who lost the insult round), on a hit
   the damage 5 + (0..15) when the other won the roll round, else 15 + (0..30) (* 0.75 when the target has the item 0x2b5), added
   to the target's score byte cm_DuelScore[0] / [1] and shown (cm_ShowDamage); the shot sound, then the target sinks
   (cm_DuelSinkDown: the duel is over) or, on a hit, bleeds, staggers and loses the damage from v024 and its health (text
   0x1102 + variant), on a miss dodges (text 0x1109 + variant) */

void cm_DuelShotAction(CHACTION *a) {
  AICHAR *tg;
  float b;
  int hit, dmg, n, shot;

  d2_SetForm(cm_TextBox, 0);
  tg = a->shot.target;
  /* the port's: the shot's outcome is the shared run's (cm_DuelShot), as cm_RunDuel / cm_DuelRound queued it */
  shot = cm_DuelShownShot[cm_DuelSide(a->shot.shooter)];
  dmg = shot >= CM_DUEL_SANK ? shot - CM_DUEL_SANK : shot;
  hit = dmg >= 0;
  if (hit) {
    if (tg == cm_DuelLeftPtr)
      cm_DuelScore[0] += dmg;
    else
      cm_DuelScore[1] += dmg;
    cm_ShowDamage(tg, (int)((tg->f01c * 0.01) * dmg), 0);
  }
  sb_PlaySample(0, "Schuss", 1, 0x3f, 0x7f, 0, 0);
  if (cm_DuelSinkDown(tg, shot) == 0) {
    if (hit != 0) {
      d3t_CreateBlood(tg->scene->obj, 0x40, 0.25f, 0.1f, 0.14f, 55.0f);
      if (tg->scene->actions == 0)
        ch_QueueAnim(tg->scene, "kampf/taumeln", 1);
      d2_SetForm(cm_TextBox, 0);
      n = cm_DuelVariant(6);
      io_PrintText(n + TXT_DUELL_INTRO_C3_AUSWAHL_SCHIESSEN_TREFFER, tg->id);
      snd_PlayVoice(tg->id, 0, "_DUELL_INTRO_C2_AUSWAHL_SCHIESSEN_TREFFER", n);
      b = (float)(tg->f01c * 0.01 * dmg);
      tg->v024 = (int)(tg->v024 - b);
    } else {
      if (tg->scene->actions == 0)
        ch_QueueAnim(tg->scene, "kampf/stich_ausweichen", 1);
      n = cm_DuelVariant(9);
      io_PrintText(n + TXT_DUELL_INTRO_C3_AUSWAHL_SCHIESSEN_DANEBEN, tg->id);
      snd_PlayVoice(tg->id, 0, "_DUELL_INTRO_C2_AUSWAHL_SCHIESSEN_DANEBEN", n);
    }
  } else
    cm_DuelOver = 1;
}
/* 0x4de900, one fighter's turn of a duel round, by the round its player chose (CMCUTINFO duel.round): 2 the insult
   (texts 0x10e8 / 0x10e9 + variant, "gestik/abfaellig"; a's skill 4 + a roll against b's: the win sets a's insult byte
   cm_DuelLeftInsultWon / cm_DuelRightInsultWon, texts 0x10f2 .. 0x10f5 by b's kind), 3 a roll against a's skill 2 (the win sets cm_DuelLeftRollWon /
   cm_DuelRightRollWon, texts 0x10f6 .. 0x10f9), 4 the pistol shot (texts 0x10fa + variant, the action cm_DuelShotAction at b); nothing once
   the duel is over. side ("A" / "B") is not read */

void cm_DuelRound(AICHAR *a, AICHAR *b, char *side) {
  CHACTION *act;
  int n, s = cm_DuelSide(a), turn;

  /* the port's: the round's pick and outcome are the shared run's log (cm_NextDuel) */
  turn = cm_DuelShown->d.turn[cm_DuelShownRound][s];
  if (turn == CM_DUEL_SKIPPED)
    return;
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  switch (cm_DuelShown->d.pick[cm_DuelShownRound][s]) {
  case 4:
    d2_SetForm(cm_TextBox, 0);
    n = cm_DuelVariant(7);
    io_PrintText(n + TXT_DUELL_INTRO_C3_AUSWAHL_SCHIESSEN, a->id);
    snd_PlayVoice(a->id, 0, "_DUELL_INTRO_C2_AUSWAHL_SCHIESSEN", n);
    cm_WaitTicks(2);
    io_PrintText((intptr_t)"$N");
    act = ch_AddActionCB(a->scene, cm_DuelShotAction, 6, 0x2e, 1);
    act->shot.target = b;
    act->shot.shooter = a;
    cm_DuelShownShot[s] = turn;
    strcpy(act->u.name, "kampf/schiessen_pistole");
    break;
  case 3:
    d2_SetForm(cm_TextBox, 0);
    if (turn == 1) {
      if (AICHAR_IS_HUMAN(a->kind))
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_AUSWEICHEN_ERFOLG, a->id);
      else
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_AUSWEICHEN_ERFOLG + 1, a->id);
      if (a == cm_DuelLeftPtr)
        cm_DuelLeftRollWon = 1;
      else
        cm_DuelRightRollWon = 1;
    } else {
      if (AICHAR_IS_HUMAN(a->kind))
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_AUSWEICHEN_MISSERFOLG, a->id);
      else
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_AUSWEICHEN_MISSERFOLG + 1,
                     a->id);
    }
    io_PrintText((intptr_t)"$N");
    break;
  case 2:
    d2_SetForm(cm_TextBox, 0);
    io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN + 1, a->id);
    n = cm_DuelVariant(8);
    io_PrintText(n + (TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN + 2));
    snd_PlayVoice(a->id, 0, "_DUELL_INTRO_C2_AUSWAHL_LAESTERN", n);
    io_PrintText((intptr_t)"$N");
    ch_QueueAnim(a->scene, "gestik/abfaellig", 1);
    cm_WaitTicks(2);
    if (turn == 1) {
      d2_SetForm(cm_TextBox, 0);
      if (AICHAR_IS_HUMAN(b->kind))
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN_ERFOLG, b->id);
      else
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN_ERFOLG + 1, b->id);
      if (a == cm_DuelLeftPtr)
        cm_DuelLeftInsultWon = 1;
      else
        cm_DuelRightInsultWon = 1;
    } else {
      d2_SetForm(cm_TextBox, 0);
      if (AICHAR_IS_HUMAN(b->kind))
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN_MISSERFOLG, b->id);
      else
        io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL_LAESTERN_MISSERFOLG + 1, b->id);
    }
    io_PrintText((intptr_t)"$N");
    break;
  }
  cm_WaitTicks(4);
}
/* 0x4ded10, "cut_MainDuell": the duel of the characters m->members[0] / [1] (copies ca / cb; with cm_SkipEvents set only
   the outcome, cm_DuelOutcome): the scene sc[m->variant], light, fog and music by the season, the scene
   "cutscenes\\duell\\enter_DUELL.esc", the duellists put at "dummy_DUELLANT_A_ENTRY" / "_B_ENTRY" with pistols, the three
   intro voices, the walk to the start and shot marks; a side whose player chose the cheat (round 1) walks to its
   "dummy_DUELL_BETRUG" mark and its second shoots at the other (cm_DuelShotAction); then up to three rounds of cm_DuelRound
   for both sides (the doctor's text when both won one) until a fighter is down (cm_DuelOver): the loser is the one with the
   lower health (text 0x111d), else a draw (0x111c); for each side the damage text (0x111e .. 0x1121: the cheater's own
   lines) and the damage taken off its health and v024; the loser loses an office he holds (texts 0x1123 + sex, the news
   0x10c7 to every character of the kinds 6 / 7, when m's host is the player's character) or the draw text 0x1122; the
   player's host sends the relations of both; then the scene is torn down */

void cm_RunDuel(G28REC *m) {
  AICHAR *a, *b, *w;
  AICHAR ca, cb;
  CHACTION *act;
  char buf[200];
  int i, n, r, v;
  struct SBBANK *snd1, *snd2;
  D3OBJECT *mark;
  int scene;
  int hita, hitb;

  {
    char sc[6][0x20] = {"duell.ed3", "duell.ed3", "duell.ed3",
                        "duell.ed3", "duell.ed3", "duell.ed3"};
    int k;

    hita = 0;
    hitb = 0;
    r = util_Random(3) - 5;
    w = 0;
    a = gm_FindChar(m->members[0]);
    b = gm_FindChar(m->members[1]);
    /* the port's: the duel is settled by its shared run (cm_NextDuel, cm_ResolveDuel), a phase after the other;
       the scene shows each as it comes (cm_DuelAskInScene) */
    if (a == 0 || b == 0 || cm_DuelSettled(m->id) < 0 || cm_DuelShown->d.called || cm_SkipEvents != 0)
      return;
    netsum_Trace("duel: party %d shown, %d against %d", m->id, a->netId, b->netId);
    v = m->variant;
    cm_LoadEventScene(sc[v]);
    cm_DuelInitVariants(10);
    cm_ApplySeason();
    k = gm_ClockSeason(&ai_Time_rec);
    if (k == 3)
      k = 0;
    else if (k == 0 || k == 2)
      k = 1;
    else if (k == 1)
      k = 2;
    d3_SetLightSet(k, 0, 1.0f, 1);
    d3_SetFogSet(0, 1, 0);
    cm_InitDamagePops();
    if (k == 0)
      cm_PlaySpecialTrack("cd2\\satisfaktion.mp3");
    else if (k == 1)
      cm_PlaySpecialTrack("cd2\\DerSeuchenzug.mp3");
    else
      cm_PlaySpecialTrack("cd2\\AmKuehlenGrabe.mp3");
  }
  snd1 = sb_LoadSampleBank("duell_sfx.sbf", 0);
  snd2 = snd_LoadVoiceBank("duell.sbf", 0);
  scene = cm_StartScript("cutscenes\\duell\\enter_DUELL.esc");
  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  ca = *a;
  cb = *b;
  cm_DuelLeftPtr = &ca;
  cm_DuelRightPtr = &cb;
  cm_DuelScore[0] = 0;
  cm_DuelScore[1] = 0;
  gm_CreateCharModel(&ca, d3_CurrentScene, 0, 0, 0, "dummy_DUELLANT_A_ENTRY");
  gm_CreateCharModel(&cb, d3_CurrentScene, 0, 0, 0, "dummy_DUELLANT_B_ENTRY");
  if (ca.scene == 0 || cb.scene == 0) {
    err_Message("cut_MainDuell(): Could not create character");
    return;
  }
  /* the port's: the copies' bodies get names of their own, as a fight's (cmfight.c cm_AddFighter). Named
     "sp_<netId>" as the duellists' bodies in the world, they were found for the messages that move those
     (ch_FindByName, the first of the name) on the duel's machines alone */
  sprintf(ca.scene->obj->name, "cmb_%i", ca.netId);
  sprintf(cb.scene->obj->name, "cmb_%i", cb.netId);
  ch_SetHandObject(ca.scene, 2, "ob_PISTOLE");
  ca.scene->pathType = 4;
  ch_SetHandObject(cb.scene, 2, "ob_PISTOLE");
  cb.scene->pathType = 4;
  for (i = 0; i < 3; i++) {
    struct SBSAMPLE *voice;

    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(v * 3 + TXT_DUELL_INTRO_UEBERFLUG_ATHMOTEXTE_FAMILIENGRUFT +
                 i);
    sprintf(buf, "_DUELL_INTRO_NEU_0%d", i);
    voice = cm_PlayVoice(-7, 0, buf, -1);
    while (voice != 0 && sb_IsPlaying(voice) != 0)
      cm_WaitTicks(2);
  }
  ch_WalkToObject(ca.scene, d3_FindObject(0, 0x100, 0, "dummy_DUELL_START_A"));
  ch_AddAction(ca.scene, 0x35,
               d3_FindObject(0, 0x100, 0, "dummy_DUELL_SCHUSS_A"));
  ch_WalkToObject(cb.scene, d3_FindObject(0, 0x100, 0, "dummy_DUELL_START_B"));
  ch_AddAction(cb.scene, 0x35,
               d3_FindObject(0, 0x100, 0, "dummy_DUELL_SCHUSS_B"));
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_DUELL_INTRO_BEGRUESSUNG_RUECKEN);
  cm_WaitTicks(4);
  io_PrintText((intptr_t)"$C");
  snd_PlayVoice(-7, 0, "_DUELL_INTRO_BEGRUESSUNG_RUECKEN", -1);
  cm_DuelAskInScene(m->id, 0);

  /* a cheater (round 1) walks to his cheat mark, and his second shoots at the other */
  if (cm_DuelShown->d.cheat[0])
    mark = d3_FindObject(0, 0x100, 0, "dummy_DUELL_BETRUG_A");
  else
    mark = d3_FindObject(0, 0x100, 0, "dummy_DUELL_SCHUSS_A");
  ch_WalkToObject(ca.scene, mark);
  ch_AddAction(ca.scene, 0x35, cb.scene->obj);
  if (cm_DuelShown->d.cheat[0]) {
    n = cm_DuelVariant(6);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText(n + TXT_DUELL_INTRO_C2_SEKUNDANTEN_KOMMENTARE);
    io_PrintText((intptr_t)"$A");
    snd_PlayVoice(r, snd2, "_DUELL_INTRO_C2_SEKUNDANTEN", n);
    act = ch_AddActionCB(ca.scene, cm_DuelShotAction, 6, 0x2e, 1);
    act->shot.target = &cb;
    act->shot.shooter = &ca;
    cm_DuelShownShot[0] = cm_DuelShown->d.cheatShot[0];
    strcpy(act->u.name, "kampf/schiessen_pistole");
    hita = 1;
  }
  if (cm_DuelShown->d.cheat[1])
    mark = d3_FindObject(0, 0x100, 0, "dummy_DUELL_BETRUG_B");
  else
    mark = d3_FindObject(0, 0x100, 0, "dummy_DUELL_SCHUSS_B");
  ch_WalkToObject(cb.scene, mark);
  ch_AddAction(cb.scene, 0x35, ca.scene->obj);
  if (cm_DuelShown->d.cheat[1]) {
    n = cm_DuelVariant(6);
    d2_SetForm(cm_TextBox, 0);
    io_PrintText(n + TXT_DUELL_INTRO_C2_SEKUNDANTEN_KOMMENTARE);
    snd_PlayVoice(r, snd2, "_DUELL_INTRO_C2_SEKUNDANTEN", n);
    act = ch_AddActionCB(cb.scene, cm_DuelShotAction, 6, 0x2e, 1);
    act->shot.target = &ca;
    act->shot.shooter = &cb;
    cm_DuelShownShot[1] = cm_DuelShown->d.cheatShot[1];
    strcpy(act->u.name, "kampf/schiessen_pistole");
    hitb = 1;
  }
  cm_WaitTicks(6);

  /* the rounds */
  cm_DuelOver = 0;
  for (i = 0; i < CM_DUEL_ROUNDS; i++) {
    cm_DuelAskInScene(m->id, i + 1);
    if (i >= cm_DuelShown->d.rounds)
      break;
    cm_DuelShownRound = i;
    cm_DuelLeftInsultWon = cm_DuelShown->d.pick[i][0] == 2 && cm_DuelShown->d.turn[i][0] == 1;
    cm_DuelRightInsultWon = cm_DuelShown->d.pick[i][1] == 2 && cm_DuelShown->d.turn[i][1] == 1;
    cm_DuelLeftRollWon = cm_DuelShown->d.pick[i][0] == 3 && cm_DuelShown->d.turn[i][0] == 1;
    cm_DuelRightRollWon = cm_DuelShown->d.pick[i][1] == 3 && cm_DuelShown->d.turn[i][1] == 1;
    if (cm_DuelShown->d.pick[i][1] == 2 || cm_DuelShown->d.pick[i][1] == 3) {
      cm_DuelRound(&cb, &ca, "B");
      cm_DuelRound(&ca, &cb, "A");
    } else {
      cm_DuelRound(&ca, &cb, "A");
      cm_DuelRound(&cb, &ca, "B");
    }
    if ((cm_DuelLeftInsultWon != 0 || cm_DuelLeftRollWon != 0) &&
        (cm_DuelRightInsultWon != 0 || cm_DuelRightRollWon != 0)) {
      n = cm_Random(9);
      d2_SetForm(cm_TextBox, 0);
      io_PrintText(n + TXT_DUELL_INTRO_C3_DOKTOR);
      snd_PlayVoice(-5, 0, "_DUELL_INTRO_C2_DOKTOR", n);
      cm_WaitTicks(5);
    }
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
  }

  /* the result: the one with the lower health is down */
  if (cm_DuelShown->d.loser != -1) {
    w = cm_DuelShown->d.loser != 0 ? &cb : &ca;
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_DUELL_INTRO_C5B, w->id, w->id);
    cm_WaitTicks(5);
  } else {
    d2_SetForm(cm_TextBox, 0);
    io_PrintText((intptr_t)"$C");
    io_PrintText(TXT_DUELL_INTRO_C5A);
  }
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  /* the port's: the scores are the log's, as the shots show them on their own time */
  cm_DuelScore[0] = (unsigned char)cm_DuelShown->d.score[0];
  cm_DuelScore[1] = (unsigned char)cm_DuelShown->d.score[1];
  if (hita == 0) {
    if (cm_DuelScore[0] != 0) {
      io_PrintText(TXT_DUELL_INTRO_D1_HEILEN_JA, ca.id);
      ca.v024 = (int)(ca.v024 + cm_DuelScore[0] * 5.0);
    } else
      io_PrintText(TXT_DUELL_INTRO_D1_HEILEN_NICHTS, ca.id, ca.id);
  } else if (cm_DuelScore[0] != 0)
    io_PrintText(TXT_DUELL_INTRO_D1_BETROGEN_VERWUNDET, ca.id);
  else
    io_PrintText(TXT_DUELL_INTRO_D1_BETROGEN_NICHTS, ca.id);
  cm_WaitTicks(4);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  if (hitb == 0) {
    if (cm_DuelScore[1] != 0) {
      io_PrintText(TXT_DUELL_INTRO_D1_HEILEN_JA, cb.id);
      cb.v024 = (int)(cb.v024 + cm_DuelScore[1] * 5.0);
    } else
      io_PrintText(TXT_DUELL_INTRO_D1_HEILEN_NICHTS, cb.id, cb.id);
  } else if (cm_DuelScore[1] != 0)
    io_PrintText(TXT_DUELL_INTRO_D1_BETROGEN_VERWUNDET, cb.id);
  else
    io_PrintText(TXT_DUELL_INTRO_D1_BETROGEN_NICHTS, cb.id);
  cm_WaitTicks(4);
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");

  /* the loser's office */
  if (w != 0) {
    if (cm_DuelShown->office) {
      io_PrintText(w->sex + (TXT_DUELL_INTRO_D2 + 1), w->id);
      snd_PlayVoice(-8, 0, "_DUELL_INTRO_D2", w->sex + 1);
    }
  } else {
    io_PrintText(TXT_DUELL_INTRO_D2, ca.id, cb.id);
    snd_PlayVoice(-8, 0, "_DUELL_INTRO_D2", 0);
  }
  cm_WaitTicks(5);
  cm_FadeToBlack();
  cm_DeleteChar(ca.scene);
  ca.scene = 0;
  cm_DeleteChar(cb.scene);
  cb.scene = 0;
  cm_StopScript(scene);
  cm_WaitEventFull(scene);
  cm_LeaveEventScene();
  sb_UnloadSampleBank(snd2);
  sb_UnloadSampleBank(snd1);
  cm_ClearDamagePops();
  cm_EndSpecialTrack();
}
/* 0x4dfa20, the duel's aftermath (the fourth callback of the duel event, cm_RegisterSceneKind kind 4) for the duellists
   m->members[0] / [1]: when one of them is held (heldRounds) the players' characters (kinds 6 / 7) among them get the news
   TXT_CUTSCENES_MB_DUELL_VERHINDERT; else when one is dead (gm_HealthRatio <= 0) the other's player gets TXT_CUTSCENES_MB_DUELL_SCHON_TOT; else each
   player's character among them sends a note naming the other (text 0x11ca + TXT_CUTSCENES_MB_DUELL_DORTHIN, cm_SendPartyNote) and the
   duel is accused (gv_Accuse 0x14, by the building of a, else of b). Returns 1 when a note went out */

int cm_DuelAftermath(G28REC *m) {
  char buf[0x200];
  AICHAR *a, *b;
  int flag;
  int bld;

  flag = 0;
  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  if (a == 0 || b == 0)
    return 0;
  if (b->heldRounds == 0 && a->heldRounds == 0) {
    if (gm_HealthRatio(a) <= 0.0f) {
      if (!AICHAR_IS_HUMAN(b->kind))
        return 0;
      he_Notice(ai_Chars[b->id].netId, -1,
                txt_Ptrs[TXT_CUTSCENES_MB_DUELL_SCHON_TOT], 0, 0x5ec, 0);
      return 0;
    }
    if (gm_HealthRatio(b) <= 0.0f) {
      if (!AICHAR_IS_HUMAN(a->kind))
        return 0;
      he_Notice(ai_Chars[a->id].netId, -1,
                txt_Ptrs[TXT_CUTSCENES_MB_DUELL_SCHON_TOT], 0, 0x5ec, 0);
      return 0;
    }
    if (AICHAR_IS_HUMAN(a->kind)) {
      txt_Format(buf, TXT_CUTSCENES_MB_DUELL_BETEILIGTE, b->id);
      strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_DUELL_DORTHIN]);
      cm_SendPartyNote(a, m, buf, "");
      flag = 1;
    }
    if (AICHAR_IS_HUMAN(b->kind)) {
      txt_Format(buf, TXT_CUTSCENES_MB_DUELL_BETEILIGTE, a->id);
      strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_DUELL_DORTHIN]);
      cm_SendPartyNote(b, m, buf, "");
      flag = 1;
    }
    if (flag != 0) {
      bld = -1;
      if (a->bld2 != 0)
        bld = a->bld2->id;
      else if (b->bld2 != 0)
        bld = b->bld2->id;
      gv_Accuse(0x14, 1, a->netId, b->netId, bld);
    }
    return flag;
  }
  if (AICHAR_IS_HUMAN(b->kind))
    he_Notice(ai_Chars[b->id].netId, -1,
              txt_Ptrs[TXT_CUTSCENES_MB_DUELL_VERHINDERT], 0, 0x5ec, 0);
  if (AICHAR_IS_HUMAN(a->kind))
    he_Notice(ai_Chars[a->id].netId, -1,
              txt_Ptrs[TXT_CUTSCENES_MB_DUELL_VERHINDERT], 0, 0x5ec, 0);
  return 0;
}
/* 0x4dfcb0, the player's choice of the duel round as a dialog ("cutscenes\\duell", text 0x10de with cm_CutChar's
   name, the timer slider): r->duel.round = 1 (the cheat) for the answer 0, 0 for the answer 1 and when the time runs
   out; r's text cleared */

void cm_DuelRoundDialog(CMCUTINFO *r, G28REC *m) {
  int view, dlg;

  view = d2_OpenForm(0, 0, "cutscenes\\duell");
  d2_PlaceMainWindow(view, 3);
  d2_SetForm(view, 0);
  io_PrintText(TXT_DUELL_INTRO_C2_BETRUEGEN, cm_CutChar->id);
  r->duel.round = 0;
  strcpy(r->text, "");
  dlg = CUT_BOX();
  cm_DialogTimer(dlg, cm_SceneDuration * 0x4b, 1);
  while (sv_RunFrame(cm_DuelRoundDialog, cm_DialogFrameFlags) != 0) {
    if (cm_DialogTimer(dlg, 0, 0) == 0)
      sv_PopRequest = 1;
    if (d2_ClickId == D2CLICK_TEXT) {
      r->duel.round = 1;
      sv_PopRequest = 1;
    } else if (d2_ClickId == 1) {
      r->duel.round = 0;
      sv_PopRequest = 1;
    }
  }
  d2_CloseView(view);
}
/* 0x4dfdd0, the player's choice of the duel round when the party scene runs ("cutscenes\\duell", text 0x10e6 with
   cm_ScenePartyRuns, cm_CutChar's name and the opponent's: of m->members[0] / [1] the one that is not cm_CutChar):
   r->duel.round = 2 / 3 / 4 for the three answers, 4 when the time runs out; r's text cleared */

void cm_DuelChooseRound(CMCUTINFO *r, G28REC *m) {
  AICHAR *a, *b, *other;
  int view, first, insult, roll, shot, dlg;

  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  other = a->netId == cm_CutChar->netId ? b : a;
  view = d2_OpenForm(0, 0, "cutscenes\\duell");
  d2_PlaceMainWindow(view, 3);
  d2_SetForm(view, 0);
  first = io_PrintText(TXT_DUELL_INTRO_C3_AUSWAHL, cm_ScenePartyRuns,
                       cm_CutChar->id, other->id);
  insult = d2_GetWinObj(view, 0, first);
  roll = d2_GetWinObj(view, 0, first + 1);
  shot = d2_GetWinObj(view, 0, first + 2);
  r->duel.round = 4;
  strcpy(r->text, "");
  dlg = CUT_BOX();
  cm_DialogTimer(dlg, cm_SceneDuration * 0x4b, 1);
  while (sv_RunFrame(cm_DuelChooseRound, cm_DialogFrameFlags) != 0) {
    cm_UpdateDamagePops();
    if (d2_ClickId != -1) {
      if (d2_PointerObj == insult)
        r->duel.round = 2;
      else if (d2_PointerObj == roll)
        r->duel.round = 3;
      else if (d2_PointerObj == shot)
        r->duel.round = 4;
      sv_PopRequest = 1;
    }
    if (cm_DialogTimer(dlg, 0, 0) == 0)
      sv_PopRequest = 1;
  }
  d2_CloseView(view);
}
/* 0x4dff80, the answer of a computer duellist (the member record r's duel.round): with cm_ScenePartyRuns == 0 the
   question of cm_DuelRoundDialog (1 / 0 by a roll of 10 > 7), else the choice of cm_DuelChooseRound (4 with 50 %, 2 with
   35 %, 3 with 15 %) */

void cm_DuelAskAI(CMCUTINFO *r, void *ctx) {
  int n;

  if (cm_ScenePartyRuns == 0) {
    if ((unsigned int)cm_Random(10) > 7)
      r->duel.round = 1;
    else
      r->duel.round = 0;
    return;
  }
  n = cm_Random(100);
  if (n > 0x32)
    r->duel.round = 4;
  else if (n > 0xf)
    r->duel.round = 2;
  else
    r->duel.round = 3;
}
/* 0x4dfff0, the player's round of the duel (the player's callback of the scene kind 4): the round dialog
   cm_DuelRoundDialog without the party scene, else the party's choice cm_DuelChooseRound */

void cm_DuelAskPlayer(CMCUTINFO *r, void *ctx) {
  G28REC *m = ctx;

  if (cm_ScenePartyRuns == 0)
    cm_DuelRoundDialog(r, m);
  else
    cm_DuelChooseRound(r, m);
}

/* the life ratio of the duellist s as cm_RunDuel's copy has it (gm_HealthRatio) */
static float cm_DuelRatio(const G28REC *m, const CMDUELRUN *d, int s) {
  AICHAR copy = *gm_FindChar(m->members[s]);

  copy.v024 = d->v024[s];
  return gm_HealthRatio(&copy);
}

/* whether the duel takes place: both duellists living (cm_RunDuel gives up without one). Once it opened it goes on,
   as the original's on its copies of the two: a duellist who dies since, by its own hit or not, is no longer asked
   (cm_HumanPlaying), and the bookings on him come to nothing (gm_AddHealth) */
static int cm_DuelGoesOn(const G28REC *p) {
  return cm_Alive(gm_FindChar(p->members[0])) && cm_Alive(gm_FindChar(p->members[1]));
}

static void cm_OpenDuel(G28REC *p) {
  CMDUELRUN *d = cm_DuelOf(p);
  int s, i;

  memset(d, 0, sizeof(*d));
  d->loser = -1;
  for (s = 0; s < 2; s++) {
    d->cheatShot[s] = CM_DUEL_SKIPPED;
    for (i = 0; i < CM_DUEL_ROUNDS; i++)
      d->turn[i][s] = CM_DUEL_SKIPPED;
  }
  d->called = !cm_DuelGoesOn(p);
  if (!d->called)
    for (s = 0; s < 2; s++)
      d->v024[s] = gm_FindChar(p->members[s])->v024;
}

/* the pick of the duellist s in the open phase: a human's, his dialog's default without one (no cheat, the shot); a
   computer's, and a human's whose player left (cm_HostAnswers), the duel's ask-AI callback's */
static int cm_DuelPick(const G28REC *p, const CMPARTYRUN *r, int s) {
  AICHAR *c = gm_FindChar(p->members[s]), *cut;
  CMCUTINFO ci;
  int a = r->answers[s], runs;

  if ((r->asked >> s & 1) && a != CM_NO_ANSWER && (r->phase == 0 ? a == 0 || a == 1 : a >= 2 && a <= 4))
    return a;
  if (c == 0 || cm_HumanPlaying(c))
    return r->phase == 0 ? 0 : 4;
  memset(&ci, 0, sizeof(ci));
  ci.playerId = c->netId;
  cut = cm_CutChar;
  runs = cm_ScenePartyRuns;
  cm_CutChar = c;
  cm_ScenePartyRuns = r->phase;
  cm_DuelAskAI(&ci, (void *)p);
  cm_CutChar = cut;
  cm_ScenePartyRuns = runs;
  return ci.duel.round;
}

/* the pistol shot of the duellist s at the other, as cm_DuelShotAction rolls it (insult / roll: who won those of the
   round): the hit's damage goes to the other's score, his life, and his copy's, unless he sinks */
static int cm_DuelShot(const G28REC *m, CMDUELRUN *d, int s, const int insult[2], const int roll[2]) {
  AICHAR *sh = gm_FindChar(m->members[s]), *tg = gm_FindChar(m->members[1 - s]);
  int t = 1 - s, hit, dmg = 0;
  float acc, b;

  acc = (float)gm_GetSkill(sh, 3);
  acc = acc * 0.8;
  if (ai_InventoryHas(sh, ob_DARTAGNANS_DUFT) != 0)
    acc = (float)(acc * 1.5);
  if (insult[t] != 0)
    acc = (float)(acc * 0.66);
  hit = (float)cm_RandomFloat() < acc;
  if (hit) {
    dmg = roll[t] != 0 ? cm_Random(0xf) + 5 : cm_Random(0x1e) + 0xf;
    if (ai_InventoryHas(tg, ob_WAFFENROCK) != 0)
      dmg = (int)(dmg * 0.75f);
    d->score[t] = (unsigned char)(d->score[t] + dmg);
  }
  if (!hit)
    return CM_DUEL_MISS;
  b = (float)(tg->f01c * 0.01 * dmg);
  d->v024[t] = (int)(d->v024[t] - b);
  gm_AddHealth(tg->id, (int)-b);
  /* @original cm_DuelSinkDown checked the life before the hit (see there) */
  if (cm_DuelRatio(m, d, t) < 0.2) {
    d->over = 1;
    return CM_DUEL_SANK + dmg;
  }
  return dmg;
}

/* the turn of the duellist s in a round (cm_DuelRound): its outcome, skipped once the duel is over */
static int cm_DuelTurn(const G28REC *m, CMDUELRUN *d, int s, int pick, int insult[2], int roll[2]) {
  AICHAR *a = gm_FindChar(m->members[s]), *b = gm_FindChar(m->members[1 - s]);
  float fa, fb;

  if (d->over)
    return CM_DUEL_SKIPPED;
  switch (pick) {
  case 4:
    return cm_DuelShot(m, d, s, insult, roll);
  case 3:
    fa = gm_GetSkill(a, 2);
    return roll[s] = (float)cm_RandomFloat() < fa;
  case 2:
    fa = gm_GetSkill(a, 4);
    fb = gm_GetSkill(b, 4);
    fa = (float)(cm_RandomFloat() + fa);
    return insult[s] = (float)(cm_RandomFloat() + fb) < fa;
  }
  return CM_DUEL_SKIPPED;
}

/* the open phase of the duel is due: the cheats and their shots, or a round's turns, the second duellist first when he
   insults or rolls (cm_RunDuel) */
static int cm_NextDuel(G28REC *p, CMPARTYRUN *r) {
  static const int none[2];
  CMDUELRUN *d = cm_DuelOf(p);
  int insult[2] = {0, 0}, roll[2] = {0, 0};
  int s, i, first;

  if (d->called)
    return 0;
  if (r->phase == 0) {
    for (s = 0; s < 2; s++)
      d->cheat[s] = cm_DuelPick(p, r, s) == 1;
    /* the seconds' shots both land: their action asks not whether the duel is over */
    for (s = 0; s < 2; s++)
      if (d->cheat[s])
        d->cheatShot[s] = cm_DuelShot(p, d, s, none, none);
    netsum_Trace("party %d: the duel's cheats %d %d, shots %d %d", p->id, d->cheat[0], d->cheat[1], d->cheatShot[0],
                 d->cheatShot[1]);
  } else {
    i = r->phase - 1;
    for (s = 0; s < 2; s++)
      d->pick[i][s] = cm_DuelPick(p, r, s);
    first = d->pick[i][1] == 2 || d->pick[i][1] == 3;
    d->turn[i][first] = cm_DuelTurn(p, d, first, d->pick[i][first], insult, roll);
    d->turn[i][!first] = cm_DuelTurn(p, d, !first, d->pick[i][!first], insult, roll);
    d->rounds = r->phase;
    netsum_Trace("party %d: the duel's round %d, picks %d %d, outcomes %d %d", p->id, r->phase, d->pick[i][0],
                 d->pick[i][1], d->turn[i][0], d->turn[i][1]);
  }
  if (d->over || r->phase >= CM_DUEL_ROUNDS)
    return 0;
  r->phase++;
  return 1;
}

/* the duel's bookings at its end, as cm_RunDuel's host sent them: the one with the lower life is down when one sank,
   and loses an office he holds (amt_SendOfficeMessage 4, the news 0x10c7 to every player as a notice); the score healed
   back five times over to each who did not cheat; both duellists' relations +15 */
static void cm_ResolveDuel(G28REC *m) {
  CMDUELRUN *d = cm_DuelOf(m);
  CMDUELLOG *log = &cm_DuelLogs[cm_DuelLogNext];
  AICHAR *c[2], *w, *h;
  AMTKIND kind;
  AMTOFFICE office;
  char text[0x400];
  int s, i;

  cm_DuelLogNext = (cm_DuelLogNext + 1) % 4;
  log->party = m->id;
  log->office = 0;
  if (!d->called && d->over)
    d->loser = cm_DuelRatio(m, d, 1) < cm_DuelRatio(m, d, 0) ? 1 : 0;
  log->d = *d;
  netsum_Trace("party %d: the duel %s, loser %d", m->id, d->called ? "called off" : "over", d->loser);
  if (d->called)
    return;
  c[0] = gm_FindChar(m->members[0]);
  c[1] = gm_FindChar(m->members[1]);
  for (s = 0; s < 2; s++)
    if (!d->cheat[s] && d->score[s] != 0)
      gm_AddHealth(c[s]->id, (int)(d->score[s] * 5.0));
  if (d->loser != -1 && (w = c[d->loser])->officeKind != 0) {
    log->office = 1;
    if (amt_FindOffice(w, &kind, &office) != 0) {
      amt_SendOfficeMessage(office.office, 0, 0, 4, 0xff);
      txt_Format(text, TXT_DUELL_AMT_VERLOREN, w->id, TXT_DUELL_AMT_VERLOREN_REPLACE + (w->sex != 0));
      for (i = 0; i < 768; i++) {
        h = &ai_Chars[i];
        if (AICHAR_IS_HUMAN(h->kind))
          he_Notice(h->netId, -1, text, 0, 0x5fe, "");
      }
    }
  }
  cm_SendRelations(c[0]->netId, c[1]->netId, 0xf, 1);
  cm_SendRelations(c[1]->netId, c[0]->netId, 0xf, 1);
}

/* 0x4e0010, the run function of scene kind 0, the picture show: loads the scene "cutscene_toby.ed3", runs the party
   twice (its members' texts, the kind's callbacks are the noop) and leaves the scene.
   The port's: the show runs shared (cm_SharedKinds) and books nothing; its party rounds are left out, as their
   answers are the noop's and each round's exchange of them waited for machines that do not show it */

void cm_RunPictureShow(G28REC *m) {
  cm_LoadEventScene("cutscene_toby.ed3");
  cm_WaitTicks(5);
  cm_LeaveEventScene();
}
static void cm_ResolveNothing(G28REC *m) {}
/* 0x4e0040, the execution's aftermath (the fourth callback of the execution event, cm_RegisterSceneKind kind 5 with the scene
   0x4e01e0) for the delinquent m->members[0]: unless m->quiet is set, the delinquent's player (kinds 6 / 7) gets the note
   text 0x11c5 + TXT_CUTSCENES_MB_HINRICHTUNG_DORTHIN; then every player's character among the other members gets the note text 0x11c8 with
   the delinquent's name (cm_SendPartyNote). The loop is written in both branches, as the original has it twice.
   Returns 0 when the delinquent is not found, else 1 */

int cm_ExecutionAftermath(G28REC *m) {
  char buf[0x200];
  AICHAR *c, *o;
  int i;

  if (m->quiet == 0) {
    c = gm_FindChar(m->members[0]);
    if (c == 0)
      return 0;
    if (AICHAR_IS_HUMAN(c->kind)) {
      txt_Format(buf, TXT_CUTSCENES_MB_HINRICHTUNG_OPFER);
      strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_HINRICHTUNG_DORTHIN]);
      cm_SendPartyNote(c, m, buf, "");
    }
    txt_Format(buf, TXT_CUTSCENES_MB_HINRICHTUNG_HISTORIE, c->id);
    for (i = 1; i < m->used; i++) {
      o = gm_FindChar(m->members[i]);
      if (o != 0 && AICHAR_IS_HUMAN(o->kind))
        cm_SendPartyNote(o, m, buf, "");
    }
  } else {
    c = gm_FindChar(m->members[0]);
    if (c == 0)
      return 0;
    txt_Format(buf, TXT_CUTSCENES_MB_HINRICHTUNG_HISTORIE, c->id);
    for (i = 1; i < m->used; i++) {
      o = gm_FindChar(m->members[i]);
      if (o != 0 && AICHAR_IS_HUMAN(o->kind))
        cm_SendPartyNote(o, m, buf, "");
    }
  }
  return 1;
}
#define CUT_NAMEREC(c)                                                         \
  ((c) != 0                                                                    \
       ? (char *)gm_CharNameRecord((c)->id)                                    \
       : (char *)gm_NameRecord(                                                \
             util_Random(2),                                                   \
             util_Random(0x5e) +                                               \
                 1)) /* a character's name record, a random one for none */
/* 0x4e01e0, one execution (the scene callback of the execution event, cm_RegisterSceneKind kind 5) of the delinquent
   m->members[0] with the others m->members[1] .. [3], the way m->variant 0 .. 4 (head, gallows (1, 2), shovel, cannon):
   the scene "Richtplatz.ed3" with a random sky of a random weather (1 heavy, 2 medium, else fair; the heavy one also calls
   cm_StartSceneRain(500)), the track "ArmerDelinquent", the four names (members [1], [0], [2], [3], a random name for one
   not found) to "hinrichtung-create", the intro; at the host's player the delinquent's health goes down by (f01c + 5);
   the way's scene, the pause dur[way], the exit scene; then cm_StopSceneRain unless the weather was fair (w 0, as the
   original tests it), the sky destroyed. Nothing when the delinquent is not found.
   The port's: the health is cm_ResolveExecution's, on every machine at the party's shared end */

void cm_RunExecution(G28REC *m) {
  int w = cm_Random(3);
  int dur[5] = {0x36b0, 0x2ee0, 0x2ee0, 0x3a98, 0x2710};
  char buf[0x100];
  AICHAR *v, *p1, *p2, *p3;
  char *end;

  v = gm_FindChar(m->members[0]);
  if (v == 0)
    return;
  p1 = gm_FindChar(m->members[1]);
  p2 = gm_FindChar(m->members[2]);
  p3 = gm_FindChar(m->members[3]);
  cm_DialogFrameFlags = 0x702c6;
  d2_CutsceneActive = 1;
  cm_LoadEventScene("Richtplatz.ed3");
  d3_SetLightSet(0, 0, 1.0f, 1);
  d3_SetFogSet(0, 0, 0);
  if (w == 1)
    cm_CreateSceneSky(sv_SkyHeavy[cm_Random(3)].name);
  else if (w == 2)
    cm_CreateSceneSky(sv_SkyMedium[cm_Random(3)].name);
  else
    cm_CreateSceneSky(sv_SkyFair[cm_Random(4)].name);
  cm_PlaySpecialTrack("cd2\\ArmerDelinquent.mp3");
  if (w == 1)
    cm_StartSceneRain(0x1f4);
  sprintf(buf, "%s ", CUT_NAMEREC(p1) + 4);
  end = buf + strlen(buf);
  sprintf(end, "%s ", CUT_NAMEREC(v) + 4);
  end = buf + strlen(buf);
  sprintf(end, "%s ", CUT_NAMEREC(p2) + 4);
  end = buf + strlen(buf);
  sprintf(end, "%s", CUT_NAMEREC(p3) + 4);
  cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-create.esc", buf);
  cm_WaitEvent(cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-intro.esc",
                                ""));
  switch (m->variant) {
  case 0:
    cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-kopf.esc",
                     "");
    break;
  case 1:
  case 2:
    cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-galgen.esc",
                     "");
    break;
  case 3:
    cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-shaufen.esc",
                     "");
    break;
  case 4:
    cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-kanone.esc",
                     "");
    break;
  }
  cm_RunSceneTicks(dur[m->variant]);
  cm_FadeToBlack();
  cm_WaitEvent(cm_StartEventArg("cutscenes\\hinrichtung\\hinrichtung-exit.esc",
                                ""));
  if (w != 0)
    cm_StopSceneRain();
  cm_DestroySceneSky();
  cm_FightStart = 0;
  cm_LeaveEventScene();
  d2_CutsceneActive = 0;
  cm_EndSpecialTrack();
}
/* the execution's booking, from cm_RunExecution (0x4e01e0), where the host's machine took it after the intro */
static void cm_ResolveExecution(G28REC *m) {
  AICHAR *v = gm_FindChar(m->members[0]);

  if (v != 0)
    gm_AddHealth(v->id, (int)-(v->f01c + 5.0f));
}
/* 0x4e0580, the check function of the wedding (scene kind 6, run function 0x4e0770) for its party m: of its two
   members m->members[0] / [1] the first gets the note text 0x11c3 naming the second (cm_SendPartyNote) when both exist
   and are of different sex; when the first is a player's character (kind 6 / 7) or an official (kind 5) every other
   player's character gets the news text 0x11c4 with both names (the port's he_Notice, as cm_CheckTrial's). 1 when the
   first is a player's character, else both get the field 0x1c8 (cm_SendSetField) and 0 */

int cm_CheckWedding(G28REC *m) {
  char buf[0x200];
  AICHAR *a, *b;
  int i;

  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  if (a != 0) {
    if (b != 0 && a->sex != b->sex) {
      if (AICHAR_IS_HUMAN(a->kind)) {
        txt_Format(buf, TXT_CUTSCENES_MB_HOCHZEIT_BETEILIGTE, b->id);
        cm_SendPartyNote(a, m, buf, "_PA_WERBUNG_EVENT_ZUSAGE_M1_00");
      }
      if (a->kind == AICHAR_PLAYER || a->kind == AICHAR_NETPLAYER || a->kind == AICHAR_COMPUTER) {
        txt_Format(buf, TXT_CUTSCENES_MB_HOCHZEIT_OTHER, a->id, b->id);
        for (i = 0; i < 768; i++) {
          if (AICHAR_IS_HUMAN(ai_Chars[i].kind) &&
              ai_Chars[i].netId != a->netId && ai_Chars[i].netId != b->netId)
            he_Notice(ai_Chars[i].netId, -1, buf, 0, 0x5fe,
                      "_PA_WERBUNG_EVENT_NACHRICHT_HOCHZEIT_M1_00");
        }
      }
      if (AICHAR_IS_HUMAN(a->kind))
        return 1;
    }
    cm_SendSetField(a->netId, AI_FIELD(AICHAR, flags1c8), 4, 0, AI_CHF_COURTING);
  }
  if (b != 0)
    cm_SendSetField(b->netId, AI_FIELD(AICHAR, flags1c8), 4, 0, AI_CHF_COURTING);
  return 0;
}
/* the wedding's bookings, from cm_RunWedding (0x4e0770): the players' characters count the mission event 0x28, both
   are no longer courting */
static void cm_ResolveWedding(G28REC *m) {
  AICHAR *a, *b;

  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  if (a == 0 || b == 0)
    return;
  if (a->kind == AICHAR_PLAYER)
    ai_CountMissionEvent(a, 0x28);
  if (b->kind == AICHAR_PLAYER)
    ai_CountMissionEvent(b, 0x28);
  cm_SendSetField(a->netId, AI_FIELD(AICHAR, flags1c8), 4, 0, AI_CHF_COURTING);
  cm_SendSetField(b->netId, AI_FIELD(AICHAR, flags1c8), 4, 0, AI_CHF_COURTING);
}
typedef struct
    CMWEDDING { /* the wedding's state (cm_RunWedding), ended by cm_EndWedding */
  int scene;    /* the speech scene (cm_StartEventArg), -1 none */
  int view;     /* the text view, -1 none */
  struct SBBANK *bank;    /* the voice bank "ADDON\\HOCHZEIT_NEU.sbf" */
  struct SBSAMPLE *voice; /* the playing voice, 0 none */
} CMWEDDING;

/* 0x4e06d0, ends a wedding scene s (a CMWEDDING: the scene, its view, the
   voice bank, the playing voice): the exit scene
   "cutscenes\\hochzeit\\hochzeit-exit.esc", the globals reset. Returns 1 */

int cm_EndWedding(void *arg) {
  CMWEDDING *s = arg;
  struct SBBANK *v;

  cm_FadeToBlack();
  if (s->voice != 0)
    sb_Stop(s->voice, 0);
  v = s->bank;
  s->voice = 0;
  sb_UnloadSampleBank(v);
  if (s->view != -1)
    d2_CloseView(s->view);
  if (s->scene != -1)
    cm_StopScript(s->scene);
  s->scene =
      cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-exit.esc", "");
  cm_WaitEvent(s->scene);
  s->scene = -1;
  s->view = -1;
  cm_FightStart = 0;
  cm_LeaveEventScene();
  cm_EndSpecialTrack();
  d2_CutsceneActive = 0;
  return 1;
}

#define WED_STEP(ms)                                                           \
  if (cm_RunSceneTicksOrClick((ms), cm_EndWedding, &st) != 0)                  \
  return /* a pause; a click ends the wedding */
#define WED_WAIT()                                                             \
  if (cm_WaitEventOrClick(st.scene, cm_EndWedding, &st) != 0)                  \
  return /* waits for the speech scene st.scene */
#define WED_VOICE(tag)                                                         \
  st.voice = cm_PlayVoice(-7, st.bank, (tag), 0);                              \
  while (sb_IsPlaying(st.voice) != 0) {                                        \
    WED_STEP(0x3e8);                                                           \
  } /* plays a voice of the bank and waits for it */
/* 0x4e0770, the wedding (the scene callback of the wedding event) of the couple m->members[0] / [1] (a the one with sex 0,
   swapped so; the players' characters, kind 6, count the mission event 0x28; both get the field 0x1c8 set): the scene
   "KIRCHE_HOCHZEIT.ed3", the track "Hochzeit", the sample bank "ADDON\\HOCHZEIT_NEU.sbf", the scenes hochzeit-create (the
   names "a b 1") / -intro and the speeches -reden1 .. -reden4 with their texts 0x1aa9 .. 0x1aad and voices, the pauses
   between; st holds the scene, the view, the bank and the voice for cm_EndWedding. A click ends it at once through
   cm_EndWedding. The original returned cm_EndWedding's result, which its caller does not read.
   The port's: what the wedding books is cm_ResolveWedding's, on every machine at the party's shared end; this is its
   presentation alone */

void cm_RunWedding(G28REC *m) {
  CMWEDDING st;
  char buf[0x100];
  AICHAR *a, *b, *t;
  GMHEAD *ha, *hb;

  a = gm_FindChar(m->members[0]);
  if (a == 0)
    return;
  b = gm_FindChar(m->members[1]);
  if (b == 0)
    return;
  cm_DialogFrameFlags = 0x702c6;
  d2_CutsceneActive = 1;
  ha = gm_CharNameRecord(a->id);
  hb = gm_CharNameRecord(b->id);
  if (a->sex == 0)
    sprintf(buf, "%s %s %i", ha->name, hb->name, 1);
  else {
    t = b;
    b = a;
    a = t;
    sprintf(buf, "%s %s %i", hb->name, ha->name, 1);
  }
  st.bank = cm_LoadVoiceBank("ADDON\\HOCHZEIT_NEU.sbf", 0);
  cm_LoadEventScene("KIRCHE_HOCHZEIT.ed3");
  cm_PlaySpecialTrack("cd2\\Hochzeit.mp3");
  st.view = d2_OpenForm(0, 0, "cutscenes\\hochzeit");
  d2_PlaceMainWindow(st.view, 3);
  d2_SetViewEnabled(st.view, 0);
  st.scene = cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-create.esc", buf);
  st.scene =
      cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-intro.esc", "");
  st.scene = cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-reden1.esc",
                              "");
  WED_STEP(0x5dc);
  d2_SetViewEnabled(st.view, 1);
  d2_SetForm(st.view, 0);
  io_PrintText(TXT_CUT_HEIRAT, a->id, b->id);
  WED_VOICE("_HOCHZEIT_NEU_MAIN_00");
  WED_STEP(0x3e8);
  d2_SetForm(st.view, 0);
  io_PrintText((intptr_t)"$C");
  d2_SetViewEnabled(st.view, 0);
  WED_WAIT();
  WED_STEP(0x3e8);

  st.scene = cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-reden2.esc",
                              "");
  d2_SetForm(st.view, 0);
  d2_SetViewEnabled(st.view, 1);
  io_PrintText(TXT_CUT_HEIRAT + 3, a->id, b->id);
  WED_VOICE("_HOCHZEIT_NEU_MAIN_03");
  WED_STEP(0x3e8);
  d2_SetForm(st.view, 0);
  io_PrintText((intptr_t)"$C");
  d2_SetViewEnabled(st.view, 0);
  WED_STEP(0x1f4);
  d2_SetViewEnabled(st.view, 1);
  d2_SetForm(st.view, 0);
  io_PrintText(TXT_CUT_HEIRAT + 2);
  WED_VOICE("_HOCHZEIT_NEU_M");
  WED_STEP(0x3e8);
  WED_WAIT();

  st.scene = cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-reden3.esc",
                              "");
  d2_SetViewEnabled(st.view, 0);
  d2_SetForm(st.view, 0);
  io_PrintText((intptr_t)"$C");
  WED_STEP(0x5dc);
  d2_SetViewEnabled(st.view, 1);
  d2_SetForm(st.view, 0);
  io_PrintText(TXT_CUT_HEIRAT + 1, b->id, a->id);
  WED_VOICE("_HOCHZEIT_NEU_MAIN_01");
  WED_STEP(0x1f4);
  d2_SetViewEnabled(st.view, 0);
  d2_SetForm(st.view, 0);
  io_PrintText((intptr_t)"$C");
  WED_STEP(0x1f4);
  d2_SetViewEnabled(st.view, 1);
  d2_SetForm(st.view, 0);
  io_PrintText(TXT_CUT_HEIRAT + 2);
  WED_VOICE("_HOCHZEIT_NEU_W");
  WED_STEP(0x1f4);
  WED_WAIT();

  st.scene = cm_StartEventArg("cutscenes\\hochzeit\\hochzeit-reden4.esc",
                              "");
  d2_SetForm(st.view, 0);
  io_PrintText(TXT_CUT_HEIRAT + 4);
  WED_VOICE("_HOCHZEIT_NEU_MAIN_04");
  WED_STEP(0x1f4);
  d2_SetViewEnabled(st.view, 0);
  d2_SetForm(st.view, 0);
  io_PrintText((intptr_t)"$C");
  WED_WAIT();
  st.scene = -1;
  cm_EndWedding(&st);
}
/* 0x4e0e90, the check function of the birth (scene kind 7, run function 0x4e0f70) for its party m: the mother
   m->members[0] and the father m->members[1]; when the mother's partner (her relatives[0]) exists and is not dead
   (kind 0xf) she gets the note text 0x11c1 with TXT_CUTSCENES_MB_GEBURT_DORTHIN (cm_SendPartyNote) and 1 is returned (the birth runs);
   else the father is killed (cm_SendKillCharacter) and 0 */

int cm_CheckBirth(G28REC *m) {
  char buf[0x200];
  AICHAR *a, *b, *p;

  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  if (a != 0 && b != 0) {
    p = gm_FindChar(a->relatives[0]);
    if (p != 0 && p->kind != AICHAR_DEAD) {
      if (AICHAR_IS_HUMAN(a->kind)) {
        txt_Format(buf, TXT_CUTSCENES_MB_GEBURT);
        strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_GEBURT_DORTHIN]);
        cm_SendPartyNote(a, m, buf, "");
      }
      return 1;
    }
    cm_SendKillCharacter(b->netId, 1);
  }
  return 0;
}
/* 0x4e0f70, a birth (the scene callback of the birth event, kind 7) of the child m->members[1] to the mother m->members[0]:
   the child's kind (+2) set to 8 and sent; the sample bank "GEBURT.sbf", the track "Geburt", the scene "Geburt.ed3" with
   "cutscenes\\geburt\\enter_Geburt.esc"; unless a click ends a pause: the voice "_GEBURT" by the sexes of mother and child
   (random 0 / 1, + 2 for a girl, + 4 when members[0] has sex 1), 2 .. 5 screams "_GEBURT_GESCHREI" with random delays; then the
   view "cutscenes\\geburt" with the text 0x1aae (a boy) / 0x1aaf and the name box ("$L%t" with the child's first name,
   15 characters) until Enter or the box losing the focus gives a non-empty name, the frames end or the tutorial runs; the
   name box's text is sent as the child's first name (16 bytes at +0x30). Nothing when one of them is not found.
   The port's: shown while the party's run is open (cm_AskInCutscene); the child's kind is cm_OpenBirth's and the
   name the run's answer (cm_ResolveBirth), on every machine */

void cm_RunBirth(G28REC *m) {
  char name[0x10];
  AICHAR *a, *b;
  struct SBBANK *bank;
  int sc, view, box, k;

  a = gm_FindChar(m->members[0]);
  b = gm_FindChar(m->members[1]);
  if (a == 0 || b == 0)
    return;
  cm_DialogFrameFlags = 0x702c6;
  d2_CutsceneActive = 1;
  bank = cm_LoadVoiceBank("GEBURT.sbf", 0);
  cm_PlaySpecialTrack("cd2\\Geburt.mp3");
  cm_LoadEventScene("Geburt.ed3");
  sc = cm_StartScript("cutscenes\\geburt\\enter_Geburt.esc");
  if (cm_RunSceneTicksOrClick(0x1964, 0, 0) == 0) {
    if (a->sex == 0) {
      if (b->sex == 0)
        cm_QueueVoice(-8, bank, "_GEBURT", cm_Random(2), 0);
      else
        cm_QueueVoice(-8, bank, "_GEBURT", cm_Random(2) + 2, 0);
    } else {
      if (b->sex == 0)
        cm_QueueVoice(-8, bank, "_GEBURT", cm_Random(2) + 4, 0);
      else
        cm_QueueVoice(-8, bank, "_GEBURT", cm_Random(2) + 6, 0);
    }
    if (cm_RunSceneTicksOrClick(0x3e8, 0, 0) == 0) {
      /* the scream's delay was util_Random's, the town's generator: it is the party's, as the other draws */
      for (k = cm_Random(4) + 2; k > 0; k--)
        cm_QueueVoice(-8, bank, "_GEBURT_GESCHREI", cm_Random(5),
                      cm_Random(0x800) + 0x3e8);
      cm_RunSceneTicksOrClick(0x1b58, 0, 0);
    }
  }
  /* past the deadline the child keeps the name it has (b->first), which the box showed */
  if (!cm_QuestionBegin(m->id))
    goto named;
  view = d2_OpenForm(0, 0, "cutscenes\\geburt");
  d2_CentreViewWindows(view);
  d2_SetForm(view, 1);
  if (b->sex == 0)
    io_PrintText(TXT_CUT_GEBURT);
  else
    io_PrintText(TXT_CUT_GEBURT + 1);
  d2_SetForm(view, 2);
  box = d2_GetWinObj(view, 2, io_PrintText((intptr_t)"$L%t", b->first));
  d2_SetObjMax(box, 0xf);
  d2_FocusInput(box);
  do {
    if (dii_Last == DIK_RETURN || d2_FocusedInput == 0) {
      strcpy(name, (char *)d2_GetObjValue(box));
      if (name[0] != 0)
        break;
      d2_FocusInput(box);
    }
  } while (sv_RunFrame(0, cm_DialogFrameFlags) != 0 && cm_TutorialActive == 0 && cm_QuestionOpen());
  if (cm_QuestionOpen()) {
    for (k = 0; k < CM_BIRTH_NAME_SLOTS; k++)
      cm_AnswerParty(m->id, k, ((int *)name)[k], -1);
    cm_AnswerDone(m->id);
  }
  cm_QuestionEnd();
  d2_CloseView(view);
named:
  cm_FadeToBlack();
  cm_StopScript(sc);
  cm_WaitEvent(sc);
  snd_ClearQueue();
  cm_UnloadVoiceBank(bank);
  cm_FightStart = 0;
  cm_LeaveEventScene();
  cm_EndSpecialTrack();
  d2_CutsceneActive = 0;
}
/* the birth's bookings, from cm_RunBirth (0x4e0f70): the child becomes a child (kind 8) when the run opens */
static void cm_OpenBirth(G28REC *m) {
  AICHAR *b = gm_FindChar(m->members[1]);
  int kind = 8;

  if (gm_FindChar(m->members[0]) == 0 || b == 0)
    return;
  cm_BeginFieldBlock(b, b->netId);
  cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, kind), &kind);
  cm_SendFieldDeltas();
}
/* and takes the name its player gave (the answer slots 0 .. 3, the 16 bytes of AICHAR.first) at the end */
static void cm_ResolveBirth(G28REC *m) {
  AICHAR *b = gm_FindChar(m->members[1]);
  int name[CM_BIRTH_NAME_SLOTS];
  int k;

  if (b == 0 || cm_PartyAnswer(m, 0) == CM_NO_ANSWER)
    return;
  for (k = 0; k < CM_BIRTH_NAME_SLOTS; k++)
    name[k] = cm_PartyAnswer(m, k);
  ((char *)name)[sizeof(name) - 1] = 0;
  cm_BeginFieldBlock(b, b->netId);
  cm_AddFieldDelta(1, 0x10, AI_FIELD(AICHAR, first), name);
  cm_SendFieldDeltas();
}
/* the death's answer slots */
#define CM_DEATH_REVIVE 0
#define CM_DEATH_HEIR 1
/* the death's outcomes (G28REC.variant, cm_OpenDeath) */
enum {
  CM_DEATH_ASK,     /* an adult relative: the player is asked (the insurance) or picks the heir */
  CM_DEATH_REVIVED, /* the insurance revived the person without asking */
  CM_DEATH_OVER,    /* a single player game ends */
  CM_DEATH_FORFEIT  /* the estate is forfeited, the person starts anew */
};
/* the forfeit's announcement for its party's cutscene, made on every machine by cm_ResolveDeath */
static char cm_EstateText[0x1fb8];
static int cm_EstateParty = -1;

/* the death's bookings, from cm_RunDeath (0x4e1250), when the run opens: its outcome, the revival without the
   question, the forfeit */
/* the insurance revives the dead person a: his life, and that it is used.
   @original cm_RunDeath (0x4e1220) left his health at the 0 his death set (gm_AddHealth 0x4fbe90 zeroes a human's
   before his kill event), so two hours later the kill event (he_RunKillPlayer 0x565db0, stage 7: health > 0) took
   him for dead, killed him and left the estate to his successor; it is 100 again, as a computer's revival keeps it */
static void cm_ReviveInsured(AICHAR *a) {
  float life = 100.0f;
  int zero = 0;
  char health = 100;

  cm_BeginFieldBlock(a, a->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, f01c), &life);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, v024), &zero);
  cm_SendFieldDeltas();
  cm_BeginFieldBlock(a, a->netId);
  cm_AddFieldValue(1, 1, AI_FIELD(AICHAR, health), &health);
  cm_SendFieldValues();
  cm_SendSetField(a->netId, AI_FIELD(AICHAR, flags1cc), 4, 2, 0);
}
static void cm_OpenDeath(G28REC *m) {
  AICHAR *a = gm_FindChar(m->members[0]);
  int kin;

  if (a == 0)
    return;
  if (gm_HasAdultRelative(a, &kin) != 0)
    m->variant = CM_DEATH_ASK;
  else if ((a->flags1cc & 1) != 0 && (a->flags1cc & 2) == 0) {
    m->variant = CM_DEATH_REVIVED;
    cm_ReviveInsured(a);
  } else if ((ai_GameFlags & GAME_SINGLE) != 0)
    m->variant = CM_DEATH_OVER;
  else {
    m->variant = CM_DEATH_FORFEIT;
    gm_ForfeitEstate(a, cm_EstateText, 1);
    cm_EstateParty = m->id;
  }
}
/* the insured person may play on: asked whether he does (cm_RunDeath) */
static int cm_DeathInsured(const AICHAR *a) { return (a->flags1cc & 1) != 0 && (a->flags1cc & 2) == 0; }
/* the heir the family tree (ai_FamilyTreeWindow's flags 0xa) lets the player of a pick: a living child of a
   (relatives[3..7]) of a kind below the town's staff and older than 10; the world goes on while he picks */
static int cm_HeirEligible(const AICHAR *a, int heir) {
  const AICHAR *h = gm_FindChar(heir);
  int k;

  for (k = 3; k < 8 && a->relatives[k] != heir; k++)
    ;
  return k < 8 && h != 0 && h->kind < AICHAR_FIRST_SPECIAL && h->health > 0 && h->age > 10;
}
/* and at the end the player's answers to the question: the revival (slot CM_DEATH_REVIVE 1), else the heir he
   picked in the family tree (slot CM_DEATH_HEIR, his netId), whom he takes over while he still may; else the
   death's event finds the successor (he_c.c he_RunKillPlayer) */
static void cm_ResolveDeath(G28REC *m) {
  AICHAR *a = gm_FindChar(m->members[0]);
  int heir;

  if (a == 0 || m->variant != CM_DEATH_ASK)
    return;
  if (cm_DeathInsured(a) && cm_PartyAnswer(m, CM_DEATH_REVIVE) == 1)
    cm_ReviveInsured(a);
  else if ((heir = cm_PartyAnswer(m, CM_DEATH_HEIR)) != CM_NO_ANSWER) {
    if (cm_HeirEligible(a, heir))
      cm_SendTakeOverCharacter(a->netId, heir);
    else
      netsum_Trace("party %d: the heir %d picked is no longer one", m->id, heir);
  }
}
/* the party whose heir the family tree picks (cm_RunDeath), -1 none: its take-over is the answer */
static int cm_HeirParty = -1;

int cm_TakeOverAnswered(int taken) {
  /* the run's own take-over, which may end it while the family tree is still open */
  if (cm_HeirParty == -1 || ai_InShared())
    return 0;
  cm_AnswerParty(cm_HeirParty, CM_DEATH_HEIR, taken, -1);
  return 1;
}
/* the test player's answer to a question, after the delay its script gave in the game's ticks: 1 when the question
   is still open then */
static int cm_TestAnswerWait(void) {
  unsigned start = tb_GameTicks;

  while (cm_QuestionOpen() && tb_GameTicks - start < tp_AnswerDelay() && sv_RunFrame(0, cm_DialogFrameFlags) != 0)
    ;
  return cm_QuestionOpen();
}
/* 0x4e1220, the check of the death scene (kind 8): 1 when the health (gm_CharacterHealth) of the dying m->members[0] is
   not above 0 */

int cm_DeathSceneCheck(G28REC *m) {
  if (gm_CharacterHealth(gm_FindChar(m->members[0])) > 0.0f)
    return 0;
  return 1;
}
/* 0x4e1250, a death (the scene callback of the death event, kind 8) of m->members[0]: the light set by the hour (the
   first of the hours 8 / 10 / 12 / 15 / 18 / 20 above ai_Time_rec.hour, 6 after 20), the track "AmKuehlenGrabe", the sample
   bank "tod.sbf", the scene "Tod.ed3" with the sky "Sky_Schoen_02" and "cutscenes\\tod\\enter_TOD.esc"; unless a click ends
   a pause: the voices "_TOD_HS" 0, 2 .. 6 queued with their delays, then the fog faded in over 0x339 ticks; the bells
   "GLOCKEN_r". Then: with an adult relative (gm_HasAdultRelative) the player whose person (flags +0x1cc: 1 without 2) may
   play on is asked (text 0x40fb): yes revives the person (f01c 100, v024 0, the flag 2), no (or another person) opens the
   family tree with TXT_CUT_TOD; without one such a person is told (0x40fc) and revived all the same; else in a
   game of the flag 8 the game is over (text 0x1ab4 with relatives, 0x1ab3 without, back to main_GameLoop); else the
   estate is forfeited (gm_ForfeitEstate) and its text shown.
   The port's: shown while the party's run is open (cm_AskInCutscene). Which of them is cm_OpenDeath's (m->variant),
   as are the revival without the question and the forfeit, on every machine when the run opens; the question's
   answer and the heir picked are the run's answers (cm_ResolveDeath) */

void cm_RunDeath(G28REC *m) {
  char buf[0x400];
  AICHAR *a = gm_FindChar(m->members[0]);
  int hours[6] = {8, 10, 12, 15, 18, 20};
  int stage, i, sc;
  struct SBBANK *bank;
  int rc, kin, revive;
  unsigned int t0;

  stage = 6;
  cm_DialogFrameFlags = 0x702c6;
  d2_CutsceneActive = 1;
  for (i = 0; i < 6; i++) {
    if (ai_Time_rec.hour < hours[i]) {
      stage = i;
      break;
    }
  }
  cm_PlaySpecialTrack("cd2\\AmKuehlenGrabe.mp3");
  bank = snd_LoadVoiceBank("tod.sbf", 1);
  cm_LoadEventScene("Tod.ed3");
  cm_CreateSceneSky("Sky_Schoen_02");
  d3_SetLightSet(stage, 0, 1.0f, 1);
  d3_SetFogSet(0, 0, 0);
  sc = cm_StartEventArg("cutscenes\\tod\\enter_TOD.esc", "");
  rc = cm_RunSceneTicksOrClick(0xbb8, 0, 0);
  if (rc == 0) {
    cm_QueueVoice(-8, bank, "_TOD_HS", 0, 0);
    cm_QueueVoice(-8, bank, "_TOD_HS", 2, 0xfa0);
    cm_QueueVoice(-8, bank, "_TOD_HS", 3, 0xbb8);
    cm_QueueVoice(-8, bank, "_TOD_HS", 4, 0x7d0);
    cm_QueueVoice(-8, bank, "_TOD_HS", 5, 0xfa0);
    cm_QueueVoice(-8, bank, "_TOD_HS", 6, 0x1f4);
    rc = cm_RunSceneTicksOrClick(0x2af8, 0, 0);
  }
  if (rc == 0) {
    t0 = d3_Time;
    while (d3_Time < t0 + 0x339 && rc == 0) {
      sv_RunFrame(0, cm_DialogFrameFlags);
      if (dm_L.rup != 0)
        rc = 1;
      d3_SetFogSet(0, 1,
                   (float)(d3_Time - t0) * (1.0f / 0x339) < 1.0f
                       ? (float)(d3_Time - t0) * (1.0f / 0x339)
                       : 1.0f);
    }
    d3_SetFogSet(0, 1, 1.0f);
    cm_RunSceneTicksOrClick(0x2cec, 0, 0);
  }
  sb_PlaySample(0, "GLOCKEN_r", 1, 0x3f, 0x7f, 0, 0);
  d2_CutsceneActive = 0;
  if (m->variant == CM_DEATH_ASK && cm_QuestionBegin(m->id)) {
    revive = 0;
    if (cm_DeathInsured(a)) {
      txt_Format(buf, TXT_MN_VERSICHERUNG_TOT, TXT_MN_VERSICHERUNG_UEBERSCHRIFT,
                 a->id);
      /* the test player plays on, after its delay */
      if (tp_ClicksCutscene())
        revive = cm_TestAnswerWait();
      else
        revive = cm_MessageBox((intptr_t)buf, 0x10);
      cm_AnswerParty(m->id, CM_DEATH_REVIVE, revive != 0, -1);
    }
    /* past the deadline the death's event picks the heir (he_c.c); the test player picks its script's, after its
       delay */
    if (revive == 0 && cm_QuestionOpen()) {
      if (tp_ClicksCutscene()) {
        if (cm_TestAnswerWait())
          cm_AnswerParty(m->id, CM_DEATH_HEIR, tp_DeathHeir(), -1);
      } else {
        cm_HeirParty = m->id;
        ai_FamilyTreeWindow(ai_Chars[ai_PlayerId].netId, 0xa, (intptr_t)txt_Ptrs[TXT_CUT_TOD],
                            cm_DialogFrameFlags);
        cm_HeirParty = -1;
      }
    }
    cm_QuestionEnd();
  } else if (m->variant == CM_DEATH_REVIVED) {
    txt_Format(buf, TXT_MN_VERSICHERUNG_TOT_AUTOMATISCH,
               TXT_MN_VERSICHERUNG_UEBERSCHRIFT, a->id);
    cm_MessageBox((intptr_t)buf, 0x10);
  } else if (m->variant == CM_DEATH_OVER) {
    gm_HasAdultRelative(a, &kin);
    a->health = 0;
    ai_GameOver = 1;
    if (kin != 0)
      txt_Format(buf, TXT_CUT_TOD + 2);
    else
      txt_Format(buf, TXT_CUT_TOD + 1, a->id);
    cm_MessageBox((intptr_t)buf, 0);
    sv_PopTo(main_GameLoop);
  } else if (cm_EstateParty == m->id)
    cm_MessageBox((intptr_t)cm_EstateText, 0x10);
  cm_AnswerDone(m->id);
  cm_FadeToBlack();
  cm_StopScript(sc);
  cm_WaitEvent(sc);
  cm_DestroySceneSky();
  cm_LeaveEventScene();
  snd_ClearQueue();
  sb_UnloadSampleBank(bank);
  cm_EndSpecialTrack();
  cm_FightStart = 0;
}
/* 0x4e1700, a bankruptcy (the scene callback of the bankruptcy event, kind 9) of m->members[0]: the light set by the hour
   (as cm_RunDeath), the sample bank "pleite.sbf", the track "DerSeuchenzug", the scene "Pleite.ed3" with the sky
   "sky_dunkel_01" and "cutscenes\\pleite\\enter_Pleite.esc" (given the light set as text); unless a click ends a pause:
   the voices "_PLEITE_HS" 0 .. 2, the rain (250), the voices 3 .. 5. Then the text 0x1ab1 (0x3fda in a game of the flag 4)
   with the person's name as a message; in a game of the flag 8 the game is over (back to main_GameLoop), else the estate is
   forfeited (gm_ForfeitEstate, its text not shown).
   The port's: the forfeit is cm_ResolveBankruptcy's, on every machine at the party's shared end */

void cm_RunBankruptcy(G28REC *m) {
  char stagetext[0x100];
  char buf[0x200];
  AICHAR *a = gm_FindChar(m->members[0]);
  int hours[6] = {8, 10, 12, 15, 18, 20};
  int i, stage, sc;
  struct SBBANK *bank;

  stage = 6;
  cm_DialogFrameFlags = 0x702c6;
  d2_CutsceneActive = 1;
  for (i = 0; i < 6; i++) {
    if (ai_Time_rec.hour < hours[i]) {
      stage = i;
      break;
    }
  }
  bank = snd_LoadVoiceBank("pleite.sbf", 1);
  cm_PlaySpecialTrack("cd2\\DerSeuchenzug.mp3");
  cm_LoadEventScene("Pleite.ed3");
  d3_SetLightSet(stage, 0, 1.0f, 1);
  d3_SetFogSet(0, 0, 0);
  cm_CreateSceneSky("sky_dunkel_01");
  sprintf(stagetext, "%i", stage);
  sc = cm_StartEventArg("cutscenes\\pleite\\enter_Pleite.esc", stagetext);
  if (cm_RunSceneTicksOrClick(0x1770, 0, 0) == 0) {
    cm_QueueVoice(-8, bank, "_PLEITE_HS", 0, 0);
    cm_QueueVoice(-8, bank, "_PLEITE_HS", 1, 0x9c4);
    cm_QueueVoice(-8, bank, "_PLEITE_HS", 2, 0x1f4);
    if (cm_RunSceneTicksOrClick(0x3e80, 0, 0) == 0) {
      cm_StartSceneRain(0xfa);
      if (cm_RunSceneTicksOrClick(0x2af8, 0, 0) == 0) {
        cm_QueueVoice(-8, bank, "_PLEITE_HS", 3, 0x251c);
        cm_QueueVoice(-8, bank, "_PLEITE_HS", 4, 0x1194);
        cm_QueueVoice(-8, bank, "_PLEITE_HS", 5, 0x1f4);
        cm_RunSceneTicksOrClick(0x5dc0, 0, 0);
      }
    }
  }
  d2_CutsceneActive = 0;
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    txt_Format(buf, TXT_CUT_PLEITE_NET, a->id);
  else
    txt_Format(buf, TXT_CUT_PLEITE, a->id);
  cm_MessageBox((intptr_t)buf, 0);
  cm_FadeToBlack();
  cm_StopScript(sc);
  cm_WaitEvent(sc);
  cm_DestroySceneSky();
  cm_StopSceneRain();
  cm_LeaveEventScene();
  snd_ClearQueue();
  sb_UnloadSampleBank(bank);
  cm_EndSpecialTrack();
  cm_FightStart = 0;
  if ((ai_GameFlags & GAME_SINGLE) != 0) {
    a->health = 0;
    ai_GameOver = 1;
    sv_PopTo(main_GameLoop);
  }
}
/* the bankruptcy's booking, from cm_RunBankruptcy (0x4e1700): a network game's bankrupt forfeits the estate (a single
   player game ends in the cutscene) */
static void cm_ResolveBankruptcy(G28REC *m) {
  char estate[0x1fb8];
  AICHAR *a = gm_FindChar(m->members[0]);

  if (a != 0 && (ai_GameFlags & GAME_SINGLE) == 0)
    gm_ForfeitEstate(a, estate, 0);
}
/* 0x4e19a0, the check function of the auction (scene kind 10, run function 0x4e1a80) for its party m: the auctioned
   building m->auction.building and its start price m->auction.price go into the text 0x3fd9, joined with
   TXT_CUTSCENES_MB_PACHT_JA in the net run (ai_GameFlags & GAME_NETWORK) or TXT_CUTSCENES_MB_PACHT_JA_NEIN; every member of the kinds 6 / 7 gets
   it as a note (cm_SendPartyNote). 0 when the building is gone (the auction is cancelled), else 1 */

int cm_CheckAuction(G28REC *m) {
  char buf[0x200];
  AICHAR *p;
  AIBLD *o;
  int i;

  o = gm_FindBuildingById(m->auction.building);
  if (o == 0)
    return 0;
  txt_Format(buf, TXT_CUTSCENES_NEU_MB_PACHT, o, m->auction.price);
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_PACHT_JA]);
  else
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_PACHT_JA_NEIN]);
  for (i = 0; i < m->used; i++) {
    p = gm_FindChar(m->members[i]);
    if (p != 0 && AICHAR_IS_HUMAN(p->kind))
      cm_SendPartyNote(p, m, buf, "");
  }
  return 1;
}
/* the port's: an auction's shared run (cm_SharedKinds[10]). Its phases are cm_RunAuction's rounds, whose bids are the
   bidders' answers; what they settled is the run's state, and the bookings come at its end (cm_ResolveAuction) */
#define CM_AUCTION_ROUNDS 5
typedef struct CMAUCTIONRUN {
  CMAUCTION req;                 /* as cm_RunAuction keeps it */
  int best;                      /* the leading bidder's index, -1 none */
  int done;                      /* 1: the rounds are over, 2: no auction (cm_RunAuction's building kinds) */
  int nbid[CM_AUCTION_ROUNDS];   /* per round its bids */
  int leading[CM_AUCTION_ROUNDS]; /* and the leading bid after it */
} CMAUCTIONRUN;
_Static_assert(sizeof(CMAUCTIONRUN) <= CM_RUN_STATE_WORDS * sizeof(int), "CMPARTYRUN.state");

static CMAUCTIONRUN *cm_AuctionOf(const G28REC *p) { return (CMAUCTIONRUN *)cm_PartyRuns[p - cm_Parties_arr].state; }

/* the auction's outcome for its cutscene (cm_RunAuction), settled in place at its end; won: the leader takes it */
typedef struct CMAUCTIONLOG {
  int party; /* -1 none */
  int rounds;
  int won;
  CMAUCTIONRUN a;
} CMAUCTIONLOG;
static CMAUCTIONLOG cm_AuctionLogs[4] = {{-1}, {-1}, {-1}, {-1}};
static int cm_AuctionLogNext;

static const CMAUCTIONLOG *cm_AuctionLogOf(int party) {
  int i;

  for (i = 0; i < 4; i++)
    if (cm_AuctionLogs[i].party == party)
      return &cm_AuctionLogs[i];
  return 0;
}

/* 0x4e1a80, an auction (the scene callback of the auction event, kind 10) of the building m->auction.building among the
   bidders m->members[0 .. used - 1] from the price m->auction.price: only for the building kinds 0xb / 0xd / 0xc (forest
   "WALDSTUECK", mine "MINE", quarry "STEINBRUCH"; else nothing, the track is not ended). The voice banks
   VERSTEIGERUNG_INTRO / _GEBOTE / _KOMMENTARE, the scene "Versteigerung.ed3" (the easel "ub_STAFELEI" textured by the
   kind), one of three auctioneers at random (model, voice "M1" / "M2" / "W1", speaker -5 / -4 / -2) on "dummy_AUKTIONATOR",
   every bidder found on his place "dummy_RP_%02i" (his head record's model). Text 0x1aa2, then up to 5 rounds: the bidders
   answer through cm_RunSceneParty (CMAUCTION; the bids in cm_CutInfos[i].session), fewer than 2 bids end it, else the
   highest bid leads and the price rises by 0x20 (the auctioneer's voice by how many bid, text 0x1aa3). The leader wins
   (text 0x1aa4); the host's game sends the building's price (field 0x69) and year (0x6d), the ownership and the payment
   (9/10 to the object 0x115 of the first building, 1/10 to the holder of office kind 0xb when there is one); with no
   leader text 0x1aa5 and the building stays with the host */

void cm_RunAuction(G28REC *m) {
  char voice[3];
  char kindName[0x40];
  char model[0x40];
  char buf[0x200];
  AIBLD *b, *first;
  AIBTYPE *t;
  AICHAR *chars[8];
  AICHAR *w, *holder;
  CHARACTER *persons[8];
  CHARACTER *auct;
  D3OBJECT *o;
  AIOBJ *q;
  GMHEAD *rec;
  CMAUCTION req;
  D3VECTOR4 pos;
  int i, k, speaker;
  struct SBBANK *bankIntro, *bankBids, *bankRemarks;
  int behavior, enter, form;
  int best, rounds, round, done;
  const CMAUCTIONLOG *log = cm_AuctionLogOf(m->id);

  if (log == 0)
    return;
  b = gm_BuildQuery(1, 1, m->auction.building);
  best = -1;
  pos.x = 0;
  pos.y = 0;
  pos.z = 0;
  pos.w = 0;
  speaker = cm_Random(3); /* which auctioneer, then his speaker id */
  cm_PlaySpecialTrack(0);
  if (b == 0)
    return;
  t = &ai_BTypesPtr[b->type];
  if (t->kind == gt_WALDSTUECK)
    sprintf(kindName, "%s", "WALDSTUECK");
  else if (t->kind == gt_MINE)
    sprintf(kindName, "%s", "MINE");
  else if (t->kind == gt_STEINBRUCH)
    sprintf(kindName, "%s", "STEINBRUCH");
  else
    return;
  req.price = m->auction.price;
  req.building = m->auction.building;
  req.count = m->used;
  for (i = 0; i < m->used; i++) {
    req.bids[i] = 0;
    chars[i] = gm_FindChar(m->members[i]);
    req.bids[i] = chars[i] != 0 ? 0 : -1;
    req.ids[i] = m->members[i];
  }
  for (; i < 8; i++) {
    chars[i] = 0;
    req.bids[i] = 0;
    req.ids[i] = -1;
  }
  bankIntro = cm_LoadVoiceBank("VERSTEIGERUNG_INTRO.sbf", 0);
  bankBids = cm_LoadVoiceBank("VERSTEIGERUNG_GEBOTE.sbf", 0);
  bankRemarks = cm_LoadVoiceBank("VERSTEIGERUNG_KOMMENTARE.sbf", 0);
  cm_LoadEventScene("Versteigerung.ed3");
  o = d3_FindObject(0, 0x40, 0, "ub_STAFELEI");
  if (o != 0) {
    if (t->kind == gt_WALDSTUECK)
      d3if_SelectTextureSet(o, o->info, 0, 1);
    else if (t->kind == gt_STEINBRUCH)
      d3if_SelectTextureSet(o, o->info, 1, 1);
    else if (t->kind == gt_MINE)
      d3if_SelectTextureSet(o, o->info, 2, 1);
  }
  /* the auctioneer */
  if (speaker == 0) {
    speaker = -5;
    sprintf(model, "%s", "buerger3_DICKER");
    sprintf(voice, "%s", "M1");
  } else if (speaker == 1) {
    speaker = -4;
    sprintf(model, "%s", "wirt2_DICKER");
    sprintf(voice, "%s", "M2");
  } else {
    speaker = -2;
    sprintf(model, "%s", "buergerin2_FRAU");
    sprintf(voice, "%s", "W1");
  }
  o = d3_FindObject(0, 0x100, 0, "dummy_AUKTIONATOR");
  if (o != 0)
    d3_PointToWorld(o, &o->pos, &pos.v);
  auct = cm_CreateChar(model, &pos.v);
  if (auct != 0) {
    ch_PlaceAtObject(auct, o);
    strcpy(auct->name, "Auktionator");
    strcpy(auct->obj->name, "Auktionator");
  }
  /* the bidders on their places */
  for (i = 0; i < m->used; i++) {
    sprintf(buf, "dummy_RP_%02i", i);
    o = d3_FindObject(0, 0x100, 0, buf);
    if (o != 0)
      d3_PointToWorld(o, &o->pos, &pos.v);
    w = chars[i];
    if (w != 0 && (rec = gm_CharNameRecord(w->id)) != 0)
      sprintf(buf, "%s", rec->name);
    else {
      k = cm_Random(3);
      if (k == 1)
        strcpy(buf, "buerger_MANN");
      else if (k == 2)
        strcpy(buf, "buerger2_MANN");
      else
        strcpy(buf, "handwerker3_MANN");
    }
    if (w != 0) {
      persons[i] = cm_CreateChar(buf, &pos.v);
      ch_PlaceAtObject(persons[i], o);
    } else
      persons[i] = 0;
  }
  behavior = cm_StartEventArg("cutscenes\\auktion\\behavior_auktionator.esc",
                              "");
  enter = cm_StartEventArg("cutscenes\\auktion\\Enterfly_auktion.esc",
                           "");
  sprintf(buf, "_VERSTEIGERUNG_INTRO_%s_00", voice);
  cm_QueueVoice(-7, bankIntro, buf, -1, 0);
  sprintf(buf, "_VERSTEIGERUNG_INTRO_%s", kindName);
  k = cm_Random(3);
  cm_QueueVoice(speaker, bankIntro, buf, k, 0x1f4);
  form = d2_OpenForm(0, 0, "cutscenes\\pacht_main");
  if (cm_SkipEvents != 0)
    d2_SetViewEnabled(form, 0);
  d2_PlaceMainWindow(form, 3);
  d2_SetForm(form, 0);
  io_PrintText(TXT_CUT_PACHT, b, req.price);
  cm_WaitEvent(enter);
  /* the rounds */
  round = 0;
  done = 0;
  for (; round < log->rounds && done == 0; round++) {
    int nbid;

    rounds = 10 - round;
    nbid = log->a.nbid[round];
    if (rounds > 6 && cm_Random(3) != 0)
      cm_QueueVoice(cm_Random(4) != 0 ? -4 : -2, bankRemarks,
                    "_VERSTEIGERUNG_KOMMENTARE", cm_Random(6),
                    cm_Random(0x200) + 0x32);
    if (nbid < 2)
      done = 1;
    else if (rounds > 6) {
      if (nbid < m->used / 2)
        cm_QueueVoice(speaker, bankBids, "_VERSTEIGERUNG_GEBOTE",
                      cm_Random(4) + 2, 0xfa);
      else
        cm_QueueVoice(speaker, bankBids, "_VERSTEIGERUNG_GEBOTE", cm_Random(2),
                      0xfa);
      d2_SetForm(form, 0);
      io_PrintText(TXT_CUT_PACHT + 1, b, round + 2, 5, nbid, log->a.leading[round]);
    }
    cm_WaitTicks(5);
  }
  best = log->a.best;
  w = log->won ? chars[best] : 0;
  if (w != 0) {
    cm_QueueVoice(speaker, bankBids, "_VERSTEIGERUNG_GEBOTE", 6, 200);
    d2_SetForm(form, 0);
    io_PrintText(TXT_CUT_PACHT + 2, w->id, log->a.req.price);
  } else {
    cm_QueueVoice(speaker, bankBids, "_VERSTEIGERUNG_GEBOTE", 7, 200);
    d2_SetForm(form, 0);
    io_PrintText(TXT_CUT_PACHT + 3, b);
  }
  cm_QueueVoice(speaker, bankBids, "_VERSTEIGERUNG_GEBOTE", 8, 0x1f4);
  cm_WaitEvent(
      cm_StartEventArg("cutscenes\\auktion\\Auktion_Outro.esc", ""));
  d2_CloseView(form);
  cm_FadeToBlack();
  cm_StopScript(behavior);
  cm_WaitEvent(behavior);
  for (i = 0; i < m->used; i++)
    if (persons[i] != 0)
      cm_DeleteChar(persons[i]);
  if (auct != 0)
    cm_DeleteChar(auct);
  cm_LeaveEventScene();
  snd_ClearQueue();
  cm_UnloadVoiceBank(bankIntro);
  cm_UnloadVoiceBank(bankBids);
  cm_UnloadVoiceBank(bankRemarks);
  cm_EndSpecialTrack();
}
/* 0x4e24c0, the auction's member callback for the player's character (cm_RunSceneParty, scene kind 10): r is the member's
   record, m the auction (cm_RunAuction). Nothing unless r->playerId is one of the bidders still in (m->bids[i] != -1) and his
   goods are worth the price; else r->session.answer = the price and the dialog "cutscenes\\pacht" (texts 0x1aa6 / 0x1aa7)
   with a value box between the price and the limit ai_AmountLimit gives (the price raised by 0x20 * 10000, at most the worth;
   both in the player's money, gm_ConvertMoney), before the timer slider runs out (cm_DialogTimer, 1500 ms): button 0 bids
   (r->session.click = 1, the answer the box's value back in the game's money), button 1 passes */

void cm_AuctionAskPlayer(CMCUTINFO *r, void *ctx) {
  CMAUCTION *m = ctx;
  AICHAR *c;
  int i, price, worth, lim, lo, hi, view, t, box, dlg;

  r->session.click = 0;
  for (i = 0; i < m->count && m->ids[i] != r->playerId; i++)
    ;
  if (i >= m->count || m->bids[i] == -1)
    return;
  r->session.answer = m->price;
  gm_BuildQuery(1, 1, m->building);
  price = m->price;
  c = gm_FindChar(r->playerId);
  if (c == 0)
    return;
  worth = gm_CharCash(c);
  ai_AmountLimit(price, worth, 0x20, &lim);
  lo = gm_ConvertMoney(price, ai_TownSlot);
  hi = gm_ConvertMoney(lim, ai_TownSlot);
  if (worth < price)
    return;
  view = d2_OpenForm(0, 0, "cutscenes\\pacht");
  d2_PlaceMainWindow(view, 3);
  d2_ClickId = -1;
  d2_SetForm(view, 0);
  t = io_PrintText(TXT_CUT_PACHT_MENU, ai_TownSlot);
  io_PrintText(TXT_CUT_PACHT_MENU + 1);
  box = d2_GetWinObj(view, 0, t);
  d2_SetObjValue(box, lo, hi, lo);
  dlg = CUT_BOX();
  cm_DialogTimer(dlg, 0x5dc, 1);
  d2_ClickId = -1;
  while (sv_RunFrame(cm_AuctionAskPlayer, cm_DialogFrameFlags) != 0) {
    if (cm_DialogTimer(dlg, 0, 0) == 0)
      sv_PopRequest = 1;
    else if (d2_ClickId != -1) {
      sv_PopRequest = 1;
      if (d2_ClickId == 1)
        ; /* passes */
      else if (d2_ClickId == D2CLICK_TEXT) {
        r->session.click = 1;
        r->session.answer = gm_PlayerFactor(d2_GetObjValue(box), ai_TownSlot);
      }
    }
  }
  d2_CloseView(view);
}
/* 0x4e26d0, the auction's member callback for a computer bidder (cm_RunSceneParty, scene kind 10): r is the member's record,
   m the auction (cm_RunAuction). Nothing unless r->playerId is one of the bidders still in (m->bids[i] != -1); else
   r->session.answer = the price, and the bidder's limit is m->countdown * 32000 + the price, or his worth
   (gm_CharCash) times a random factor 0.3 .. 0.47 when that is less. A limit below the price, or price / limit not
   below a random 0 .. 1, gives no bid; else r->session.click = 1 and the bid is the price plus a random part of the margin
   (at most the price again) scaled by m->countdown / 10, plus its remainder modulo 32 */

void cm_AuctionAskAI(CMCUTINFO *r, void *ctx) {
  CMAUCTION *m = ctx;
  AICHAR *c;
  float lim;
  int i, price, v, x;

  r->session.click = 0;
  for (i = 0; i < m->count && m->ids[i] != r->playerId; i++)
    ;
  if (i >= m->count || m->bids[i] == -1)
    return;
  r->session.answer = m->price;
  gm_BuildQuery(1, 1, m->building);
  price = m->price;
  c = gm_FindChar(r->playerId);
  if (c == 0)
    return;
  lim = (float)(m->countdown * 32000 + price);
  v = (int)(gm_CharCash(c) *
                        ((float)cm_RandomFloat() * 0.16666667f + 0.3f) <
                    lim
                ? gm_CharCash(c) *
                      ((float)cm_RandomFloat() * 0.16666667f + 0.3f)
                : lim);
  if (v < price)
    return;
  lim = (float)price;
  if ((float)cm_RandomFloat() > lim / v) {
    if (v > price * 2)
      v = price * 2;
    v -= price;
    r->session.click = 1;
    x = (int)(cm_Random(v) * (m->countdown * 0.1f) + lim);
    r->session.answer = x + x % 32;
  }
}
/* cm_RunAuction's start: only a forest, a mine or a quarry is auctioned; a bidder found is in */
static void cm_OpenAuction(G28REC *m) {
  CMAUCTIONRUN *a = cm_AuctionOf(m);
  AIBLD *b = gm_BuildQuery(1, 1, m->auction.building);
  int i, kind;

  memset(a, 0, sizeof(*a));
  a->best = -1;
  kind = b != 0 ? ai_BTypesPtr[b->type].kind : -1;
  if (kind != gt_WALDSTUECK && kind != gt_MINE && kind != gt_STEINBRUCH)
    a->done = 2;
  a->req.price = m->auction.price;
  a->req.building = m->auction.building;
  a->req.count = m->used;
  for (i = 0; i < 8; i++) {
    a->req.bids[i] = i < m->used && gm_FindChar(m->members[i]) != 0 ? 0 : -1;
    a->req.ids[i] = i < m->used ? m->members[i] : -1;
  }
  a->req.countdown = 10;
}

/* the bid of the bidder i in the open round, 0 none: a human's own, a computer's by its ask-AI callback. A bidder
   who died or whose player left since bids no more */
static int cm_AuctionBid(const G28REC *m, const CMPARTYRUN *r, CMAUCTIONRUN *a, int i, int *bid) {
  AICHAR *c = gm_FindChar(m->members[i]);
  CMCUTINFO ci;

  if (!cm_CouncilPresent(c))
    return 0;
  if (AICHAR_IS_HUMAN(c->kind)) {
    *bid = r->answers[i];
    return (r->asked >> i & 1) && *bid != CM_NO_ANSWER && *bid >= 0;
  }
  memset(&ci, 0, sizeof(ci));
  ci.playerId = c->netId;
  cm_AuctionAskAI(&ci, &a->req);
  *bid = ci.session.answer;
  return ci.session.click != 0;
}

/* the open round is due: its bids taken as cm_RunAuction takes them from its scene party, every bidder asked with
   the round's state before any of them is taken */
static int cm_NextAuction(G28REC *m, CMPARTYRUN *r) {
  CMAUCTIONRUN *a = cm_AuctionOf(m);
  int i, rounds, top = 0, nbid = 0, bid, bids[8], in[8];

  if (a->done != 0)
    return 0;
  rounds = 10 - r->phase;
  a->req.countdown = rounds;
  for (i = 0; i < m->used && i < 8; i++)
    in[i] = cm_AuctionBid(m, r, a, i, &bids[i]);
  for (i = 0; i < m->used && i < 8; i++) {
    bid = bids[i];
    if (in[i]) {
      a->req.bids[i] = bid;
      if (top < bid) {
        top = bid;
        a->best = i;
        a->req.price = bid;
      }
      nbid++;
    } else
      a->req.bids[i] = -1;
  }
  /* @original 0x4e1a80: a round without bids left the leader's bid at -1, which the winner then paid */
  if (nbid == 0 && a->best != -1 && r->phase > 0)
    a->req.bids[a->best] = a->leading[r->phase - 1];
  a->nbid[r->phase] = nbid;
  a->leading[r->phase] = a->best != -1 ? a->req.bids[a->best] : -1;
  netsum_Trace("party %d: auction round %d, %d bids, the lead %d at %d", m->id, r->phase, nbid, a->best,
               a->req.price);
  if (nbid < 2)
    a->done = 1;
  else if (rounds > 6)
    a->req.price += 0x20;
  if (a->done != 0 || r->phase + 1 >= CM_AUCTION_ROUNDS) {
    a->done = 1;
    return 0;
  }
  r->phase++;
  return 1;
}

/* the auction's bookings at its end, as cm_RunAuction's host sent them: the leader pays his last bid, 9/10 to the
   town's chest and 1/10 to the holder of the office of kind 0xb (all to the chest without one), and takes the
   building, its price and year set; without a leader the town keeps it. One who died or left since takes nothing */
static void cm_ResolveAuction(G28REC *m) {
  CMAUCTIONRUN *a = cm_AuctionOf(m);
  CMAUCTIONLOG *log = &cm_AuctionLogs[cm_AuctionLogNext];
  AICHAR *w, *holder;
  AIBLD *b, *first;
  AIOBJ *q;
  int i, price, year;

  cm_AuctionLogNext = (cm_AuctionLogNext + 1) % 4;
  log->party = m->id;
  log->a = *a;
  log->rounds = cm_PartyRuns[m - cm_Parties_arr].phase + 1;
  log->won = 0;
  b = gm_BuildQuery(1, 1, m->auction.building);
  if (a->done == 2 || b == 0)
    return;
  w = a->best > -1 ? gm_FindChar(m->members[a->best]) : 0;
  if (!cm_CouncilPresent(w)) {
    cm_SendOwnership(b->id, ai_TownChar->netId, ai_TownChar->netId);
    return;
  }
  log->won = 1;
  price = a->req.bids[a->best];
  year = ai_Time_rec.year;
  holder = 0;
  for (i = 0; i < 768; i++) {
    if (ai_Chars[i].officeKind == 0xb) {
      holder = &ai_Chars[i];
      break;
    }
  }
  cm_BeginFieldBlock(b, b->id);
  cm_AddFieldDelta(4, 1, 0x69, &price);
  cm_AddFieldDelta(4, 1, AI_FIELD(AIBLD, exchangeFee), &year);
  cm_SendFieldDeltas();
  cm_SendOwnership(b->id, ai_TownChar->netId, w->netId);
  first = gm_FirstBuilding(1);
  q = gm_Query(first->objList, 2, 6, 0, ob_STADTKASSE);
  if (w == holder)
    cm_SendMoveGoodsUnchecked(q->objId, w->netId, 0, (int)(a->req.bids[a->best] * 0.9f));
  else if (holder != 0) {
    cm_SendMoveGoodsUnchecked(q->objId, w->netId, 0, (int)(a->req.bids[a->best] * 0.9f));
    cm_SendMoveGoodsUnchecked(holder->netId, w->netId, 0, (int)(a->req.bids[a->best] * 0.1f));
  } else
    cm_SendMoveGoodsUnchecked(q->objId, w->netId, 0, a->req.bids[a->best]);
}

/* the round's question on the machine of a player it asks: his bid, else only that he is done (no bid) */
static void cm_AskAuction(G28REC *p) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];
  CMAUCTIONRUN a = *cm_AuctionOf(p);
  AICHAR *me = &ai_Chars[ai_PlayerId];
  CMCUTINFO ci;
  int id = p->id, slot, raise;

  for (slot = 0; slot < 8 && ((r->asked >> slot & 1) == 0 || p->members[slot] != me->netId); slot++)
    ;
  if (slot == 8)
    return;
  memset(&ci, 0, sizeof(ci));
  ci.playerId = me->netId;
  a.req.countdown = 10 - r->phase;
  if (tp_ClicksCutscene()) {
    raise = tp_AuctionRaise();
    ci.session.click = raise > 0;
    ci.session.answer = a.req.price + raise;
  } else {
    if (!cm_QuestionBegin(id))
      return;
    cm_AuctionAskPlayer(&ci, &a.req);
    if (!cm_QuestionOpen())
      return;
    cm_QuestionEnd();
  }
  if (ci.session.click != 0)
    cm_SendPartyInput(p, slot, ci.session.answer, -1, slot);
  else
    cm_SendPartyInput(p, CM_NO_SLOT, 0, 0, slot);
}

/* 0x4e2860, the run function of scene kind 11, the sale of the object m->thing (of the seller m->members[0] to the
   buyers m->members[1 .. 4]): the scene of the object (gm_FindById, cm_ShowObjectScene with the place id 0x17), or
   "ob_SALON.ed3" when it has none; a pause of 5 ticks, then every buyer and the seller raise their relation to each
   other by 10 (cm_SendRelations, both ways).
   The port's: the relations are cm_ResolveSale's, on every machine at the party's shared end, once: the original's
   every machine ran the sale (it has no check) and sent them */

void cm_RunSale(G28REC *m) {
  AIBLD *o;
  int f;

  f = 0;
  cm_PlaySpecialTrack(0);
  gm_FindById(&o, 0, 0, m->thing);
  if (o != 0)
    cm_ShowObjectScene(o, 0x17);
  else {
    f = 1;
    cm_LoadEventScene("ob_SALON.ed3");
  }
  cm_WaitTicks(5);
  if (f != 0) {
    cm_FadeToBlack();
    cm_LeaveEventScene();
  }
  cm_EndSpecialTrack();
}
/* the sale's bookings, from cm_RunSale (0x4e2860) */
static void cm_ResolveSale(G28REC *m) {
  int i;

  for (i = 1; i <= 4; i++) {
    if (m->members[i] != -1) {
      cm_SendRelations(m->members[0], m->members[i], 10, 1);
      cm_SendRelations(m->members[i], m->members[0], 10, 1);
    }
  }
}

/* 0x4e2910, shows the scene of the object o (a building record) for the place id: when o is the current building
   (ai_PlayerBuilding / ai_FallbackBuilding) and its main room is that id, only the frozen screen is drawn (the party's
   window flag 0x20) and the screen fades to black; else the place of the id in o's object list (gm_Query) gets its
   scene selected - of the object (init_ObjectUniverse, loaded first when it is not loaded or still dirty) or, for a
   home, of the building kind (init_BuildingUniverse) - and shown (init_ShowBuildingScene); the scene flags are
   inflated without the stop bit 2. Nothing in the replay mode (cm_SkipEvents) */
void cm_ShowObjectScene(AIBLD *o, int id) {
  AIBLD *b;
  int k;

  if (cm_SkipEvents != 0)
    return;
  b = o;
  if ((ai_PlayerBuilding == b && ai_PanelRoom(b) == id) ||
      (ai_FallbackBuilding == b && ai_PanelRoom(b) == id)) {
    if (cm_CurrentFight->flags & 0x20) {
      d2_ClearSurface(d2_ScreenSurf);
    }
    if (cm_SceneFade != 0) {
      d2_ReleaseFade(cm_SceneFade);
      cm_SceneFade = 0;
      d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a,
                   0xa);
    }
    return;
  }
  if (gm_Query(b->objList, 1, 0, id) != 0) {
    if (gm_IsCountrySite(o) == 0) {
      if (init_ObjectUniverse[id] != -2) {
        if (init_ObjectUniverse[id] == -1 ||
            d3_Scenes_afa5[init_ObjectUniverse[id]].dirty != 0)
          init_LoadObjectScene(id);
        d3if_SelectScene(init_ObjectUniverse[id], 0);
        init_ShowBuildingScene(b, id);
      }
    } else {
      k = (unsigned char)ai_BTypesPtr[b->type].kind;
      if (init_BuildingUniverse[k] != 0) {
        if (init_BuildingUniverse[k] == -1 ||
            d3_Scenes_afa5[init_BuildingUniverse[k]].dirty != 0)
          init_LoadBuildingScene(k);
        k = (unsigned char)ai_BTypesPtr[b->type].kind;
        d3if_SelectScene(init_BuildingUniverse[k], 0);
        init_ShowBuildingScene(b, ob_AUSSEN_RAUM);
      }
    }
  }
  if (d3_SceneFlags != 0) {
    cm_SceneInflateFlags = d3_SceneFlags;
    d3_InflateScene(d3_SceneFlags & ~2);
    cm_SceneInflateFlags = cm_SceneInflateFlags & ~2;
  }
  if (cm_CurrentFight->flags & 0x20) {
    d2_ClearSurface(d2_ScreenSurf);
  }
  if (cm_SceneFade != 0) {
    d2_ReleaseFade(cm_SceneFade);
    cm_SceneFade = 0;
    d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a,
                 0xa);
  }
}

/* the random seed of the scenes (0x92c4e0), a linear congruence; the number is the high word modulo 0x7fff */

/* 0x4e2bd0, d2_SetViewEnabled for the scene helpers: in the replay mode (cm_SkipEvents) the view is always disabled */
void cm_SetViewEnabled(int view, int on) {
  if (cm_SkipEvents != 0) {
    d2_SetViewEnabled(view, 0);
    return;
  }
  d2_SetViewEnabled(view, on);
}
/* 0x4e2bf0, loads the script name (evt_Load), runs it (evt_RunScript) and returns its id; 0 when it does not load or in
   the replay mode (cm_SkipEvents) */

int cm_StartScript(char *name) {
  EVTSCRIPT *p;

  if (cm_SkipEvents == 0) {
    p = evt_Load(name);
    if (p != 0) {
      evt_RunScript(p);
      return p->id;
    }
  }
  return 0;
}
/* 0x4e2c30, the same with a second argument for 0x429c40 */

int cm_StartEventArg(char *name, char *cmd) {
  EVTSCRIPT *p;

  if (cm_SkipEvents == 0) {
    p = evt_Load(name);
    if (p != 0) {
      evt_RunCommand(p, cmd);
      return p->id;
    }
  }
  return 0;
}
/* 0x4e2c70, runs the frame wait (0x5309a0, flag 0x8000) and 0x4284a0(a) until it says 0 */

void cm_WaitEvent(int a) {
  if (cm_SkipEvents == 0) {
    if (sv_RunFrame(0, cm_DialogFrameFlags | 0x8000) != 0) {
      do {
        if (evt_FindById(a) == 0)
          break;
      } while (sv_RunFrame(0, cm_DialogFrameFlags | 0x8000) != 0);
    }
  }
}
/* the port's: a cutscene runs for presentation alone (cm_RunOwedParties) */
static int cm_Presenting;

/* the port's: the test player's click on such a cutscene (testplay.h tp_ClicksCutscene) */
static int cm_TestClick(void) { return cm_Presenting && tp_ClicksCutscene(); }

/* 0x4e2cc0, like 0x4e2c70, but ends with the callback cb(arg) and 1 as soon as 0x14673a0 is set */

int cm_WaitEventOrClick(int a, int (*cb)(void *), void *arg) {
  if (cm_SkipEvents != 0)
    return 0;
  while (sv_RunFrame(0, cm_DialogFrameFlags | 0x8000) != 0) {
    if (evt_FindById(a) == 0)
      return 0;
    if (dm_L.rup != 0 || cm_TestClick()) {
      if (cb != 0)
        return cb(arg);
      return 1;
    }
  }
  return 0;
}
/* 0x4e2d40, 0x4e2c70 with the frame wait flags 0x79706 */

void cm_WaitEventFull(int a) {
  if (cm_SkipEvents == 0) {
    if (sv_RunFrame(0, 0x79706) != 0) {
      do {
        if (evt_FindById(a) == 0)
          break;
      } while (sv_RunFrame(0, 0x79706) != 0);
    }
  }
}
/* 0x4e2d90, 0x429e90 of what 0x4284a0 finds */

void cm_StopScript(int a) {
  EVTSCRIPT *r;

  if (cm_SkipEvents == 0) {
    r = evt_FindById(a);
    if (r != 0)
      evt_Stop(r);
  }
}
/* 0x4e2dc0, evt_Stop of every used script of evt_Scripts (128) that runs (flags bit 1) for the group -2 */

int cm_StopGroupScripts(void) {
  int i;
  EVTSCRIPT *e;

  for (i = 0; i < 0x80; i++) {
    e = &evt_Scripts[i];
    if (e->id != -1 && (e->flags & 1) && e->group == -2)
      evt_Stop(e);
  }
  return 0;
}
/* 0x4e2e00, waits frame by frame (sv_RunFrame, flags 0x79706) until no used script of evt_Scripts (128) runs for the group
   -2 (the ones cm_StopGroupScripts stops), or the frames end; cm_LeaveEventScene waits so */

void cm_WaitGroupScripts(void) {
  int i;
  EVTSCRIPT *e;

  while (sv_RunFrame(0, 0x79706) != 0) {
    e = evt_Scripts;
    i = 0;
    do {
      if (e->id != -1 && e->group == -2)
        goto busy;
      i++;
      e++;
    } while (i < 0x80);
    return;
  busy:;
  }
}
/* 0x4e2e60, loads the scene file name into a free scene ("scenes/*%s"), selects it, sets the detail flags of its +0x1c70 byte by the
   setting 0x6f35ca (bits 3 / 4), freezes the screen (0x6ed924 / 0x6ed92c) when the window flag +0x26 & 0x20 of 0x6f0d90 is set, runs the
   scene's callback (+0x3c8 -> +0x210) once, counts the scene depth 0x6f0d9c and fades from black ("BLACK", 0x5a ticks). Not in the replay mode */

void cm_LoadEventScene(char *name) {
  char path[0x80];
  int idx, sh, k;

  if (cm_SkipEvents != 0)
    return;
  idx = d3t_FindFreeScene();
  d3if_SelectScene(idx, 0);
  sprintf(path, "scenes/*%s", name);
  d3_LoadScene(path, 0, 0);
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  d3if_SelectScene(idx, 0);
  if (d3_Terrain != 0) {
    /* no floor cache in the TL (no d3fl_SetDetail) */
    if (ai_GfxFloorLod == 0) {
      sh = 2;
      d3_Terrain->lod = 2;
    } else {
      sh = 1;
      d3_Terrain->lod = 1;
    }
    d3fl_SetShift(d3_Terrain, sh >> 1, 1);
  }
  if (cm_CurrentFight->flags & 0x20) {
    d2_ClearSurface(d2_ScreenSurf);
  }
  if (gm_ClockSeason(&ai_Time_rec) == 3)
    sv_UpdateSkyColors();
  k = cm_SceneDepth + 1;
  evt_NoGroup = -2;
  cm_SceneDepth = k;
  if (d3_DefaultScene != 0 && d3_DefaultScene->events != 0 &&
      d3_DefaultScene->events[4].fn != 0)
    d3_DefaultScene->events[4].fn(d3_DefaultScene, 4,
                                  d3_DefaultScene->events[4].name, 0);
  cm_SceneEnterScript = evt_LastId;
  d3if_Prerender(1);
  if (cm_SceneFade != 0) {
    d2_ReleaseFade(cm_SceneFade);
    cm_SceneFade = 0;
  }
  d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 0xa);
}
/* 0x4e3060, fades the screen to black ("BLACK", 0x5a ticks) and waits until the fade has reached its end flag (+0 & 4) */

void cm_FadeToBlack(void) {
  if (cm_SkipEvents == 0) {
    cm_SceneFade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 1);
    if (!(cm_SceneFade->flags & 4)) {
      do {
        sv_RunFrame(0, cm_DialogFrameFlags | 0x80);
      } while (!(cm_SceneFade->flags & 4));
    }
  }
}
/* 0x4e30c0, leaves the event scene (unless replaying or no scene is entered, cm_SceneDepth): stops the script that was the
   last when the scene was entered (cm_SceneEnterScript), runs the scene's event 5 (D3SCENE.events), waits while the last
   started script (evt_LastId) runs, stops and waits for the scene's scripts (group -2: cm_StopGroupScripts,
   cm_WaitGroupScripts), waits while the entering script runs; then frees the scene's height map (d3sm_Destroy), the
   camera's path and its move, resets the 3D interface (d3if_Reset) and lowers cm_SceneDepth */

void cm_LeaveEventScene(void) {
  EVTSCRIPT *e;

  if (cm_SkipEvents != 0 || cm_SceneDepth <= 0)
    return;
  if (cm_SceneEnterScript != -1) {
    e = evt_FindById(cm_SceneEnterScript);
    if (e != 0)
      evt_Stop(e);
  }
  if (d3_DefaultScene != 0 && d3_DefaultScene->events != 0 &&
      d3_DefaultScene->events[5].fn != 0)
    d3_DefaultScene->events[5].fn(d3_DefaultScene, 5,
                                  d3_DefaultScene->events[5].name, 0);
  if (evt_LastId != -1) {
    e = evt_FindById(evt_LastId);
    while (e != 0 && (e->flags & 1)) {
      sv_RunFrame(0, cm_DialogFrameFlags | 0x80);
      e = evt_FindById(evt_LastId);
    }
  }
  cm_StopGroupScripts();
  cm_WaitGroupScripts();
  if (cm_SceneEnterScript != -1) {
    e = evt_FindById(cm_SceneEnterScript);
    while (e != 0 && (e->flags & 1)) {
      sv_RunFrame(0, cm_DialogFrameFlags | 0x80);
      e = evt_FindById(cm_SceneEnterScript);
    }
  }
  if (d3_DefaultScene->hmap != 0) {
    d3sm_Destroy(d3_DefaultScene->hmap);
    d3_DefaultScene->hmap = 0;
  }
  d3anim_FreePath(d3_pCamera);
  d3t_CamMove = 0;
  d3t_CamMoving = 0;
  d3if_Reset();
  cm_SceneDepth--;
}
/* 0x4e3210, the scene's tick counter 0x6f0d80: 0x6f0d88 tells whether it was past 0x6f0d84 */

void cm_SceneTick(void) {
  cm_SceneTimedOut = cm_SceneTicks > cm_SceneDeadline;
  cm_SceneTicks++;
}
/* 0x4e3230, 0x403390 (its arguments are passed on untouched) unless the replay mode is on */

CHARACTER *cm_CreateChar(char *name, D3VECTOR *pos) {
  if (cm_SkipEvents != 0)
    return 0;
  return ch_Create(name, pos);
}
/* 0x4e3250, the scene helpers 0x4e3250 .. 0x4e3640 pass their arguments on to the sound / object calls unless the replay mode (0x6f0d8c) is on */

int cm_DeleteChar(CHARACTER *a) {
  if (cm_SkipEvents != 0)
    return 1;
  return ch_Delete(a);
}
/* 0x4e3270, loads the voice bank name (snd_LoadVoiceBank; a set preloads its entries), 0 in the replay mode */

struct SBBANK *cm_LoadVoiceBank(char *name, int a) {
  if (cm_SkipEvents != 0)
    return 0;
  return snd_LoadVoiceBank(name, a);
}
/* 0x4e3290, drops the reference of the voice bank a (sb_UnloadSampleBank), 0 in the replay mode */

int cm_UnloadVoiceBank(struct SBBANK *a) {
  if (cm_SkipEvents != 0)
    return 0;
  return sb_UnloadSampleBank(a);
}
/* 0x4e32b0, plays the voice sample of speaker id in bank (text, var pick the sample; snd_PlayVoice), 0 in the replay mode */

struct SBSAMPLE *cm_PlayVoice(int id, struct SBBANK *bank, char *text,
                              int var) {
  if (cm_SkipEvents != 0)
    return 0;
  return snd_PlayVoice(id, bank, text, var);
}
/* 0x4e32d0, queues the voice sample of speaker id in bank (text, var pick the sample; snd_QueueVoice) after delay, 0 in the replay mode */

struct SBSAMPLE *cm_QueueVoice(int id, struct SBBANK *bank, char *text, int var,
                               unsigned int delay) {
  if (cm_SkipEvents != 0)
    return 0;
  return snd_QueueVoice(id, bank, text, var, delay);
}
/* 0x4e32f0, unless replaying: the scene's sky cm_SceneSky (also d3_Sky; d3sky_Create horizon -2.25, fog start -0.2, scale 600)
   with the one layer cm_SkyLayer of the texture tex (flags 0, scale 3.0, v scale 0.8, v offset -0.25, as the SVSKYREC records
   give them), standing still and faded in to 255 over 10.0 */

void cm_CreateSceneSky(char *tex) {
  D3TEXFLAGS flags;

  if (cm_SkipEvents == 0) {
    d3_Sky = cm_SceneSky = d3sky_Create(-2.25f, -0.2f, 600.0f);
    flags.all = 0;
    flags.b[2] = 0;
    cm_SkyLayer =
        d3sky_CreateLayer(cm_SceneSky, 0, tex, flags, 3.0f, 0, 0.8f, -0.25f);
    d3sky_SetLayerSpeed(cm_SceneSky, cm_SkyLayer, 0);
    d3sky_FadeLayer(cm_SceneSky, cm_SkyLayer, 0xff, 10.0f);
  }
}
/* 0x4e3390, releases the scene's sound / object slot 0x6f0db8 (0x45d800 first when 0x6f0db4 is set) */

void cm_DestroySceneSky(void) {
  if (cm_SkipEvents == 0) {
    if (cm_SkyLayer != 0)
      d3sky_DeleteLayer(cm_SceneSky, cm_SkyLayer);
    d3sky_Destroy(cm_SceneSky);
    d3_Sky = 0;
  }
}
/* 0x4e33d0, remembers the result of 0x413b30(a) in 0x6f0dbc */

void cm_StartSceneRain(int a) {
  if (cm_SkipEvents == 0)
    cm_SceneRain = d3t_CreateRain(a);
}
/* 0x4e33f0, frees the thing 0x4e33d0 remembered */

void cm_StopSceneRain(void) {
  if (cm_SkipEvents == 0) {
    d3t_DeleteRain(cm_SceneRain);
    cm_SceneRain = 0;
  }
}
/* 0x4e3420, runs the scene for a ticks (frame wait with the flag 0x8000): the end sets the stop flag 0x6f22a0 */

void cm_WaitTicks(int a) {
  int start;

  start = cm_SceneTicks;
  if (cm_SkipEvents == 0) {
    if (sv_RunFrame(cm_WaitTicks, cm_DialogFrameFlags | 0x8000) != 0) {
      do {
        if (cm_SceneTicks >= start + a)
          sv_PopRequest = 1;
        cm_UpdateDamagePops();
        cm_ShowPartyTexts(cm_CurrentFight);
      } while (sv_RunFrame(cm_WaitTicks, cm_DialogFrameFlags | 0x8000) != 0);
    }
  }
}
/* 0x4e3490, runs the scene's frames (sv_RunFrame with cm_RunSceneTicks) for ticks * 1/14 time units of d3_Time, showing the
   party's texts each frame (cm_UpdateDamagePops, cm_ShowPartyTexts); a right click (dm_L.rup) ends it at once with cb(arg) as the
   result (1 without cb), else 0. Nothing (0) when replaying */

int cm_RunSceneTicksOrClick(int ticks, int (*cb)(void *), void *arg) {
  int start, res;

  start = d3_Time;
  res = 0;
  if (cm_SkipEvents != 0)
    return 0;
  if (sv_RunFrame(cm_RunSceneTicks, cm_DialogFrameFlags | 0x8000) != 0) {
    do {
      if (dm_L.rup != 0 || cm_TestClick()) {
        if (cb != 0)
          res = cb(arg);
        else
          res = 1;
        sv_PopRequest = 1;
      } else if ((double)d3_Time >= ticks * (1.0 / 14) + start)
        sv_PopRequest = 1;
      cm_UpdateDamagePops();
      cm_ShowPartyTexts(cm_CurrentFight);
    } while (sv_RunFrame(cm_RunSceneTicks, cm_DialogFrameFlags | 0x8000) != 0);
  }
  return res;
}
/* 0x4e3570, runs the scene for a ticks of 14 ms (d3_Time based): the end sets the stop flag 0x6f22a0 */

void cm_RunSceneTicks(int a) {
  int start;
  double lim;

  start = d3_Time;
  if (cm_SkipEvents == 0) {
    if (sv_RunFrame(cm_RunSceneTicks, cm_DialogFrameFlags | 0x8000) != 0) {
      lim = (double)a * (1.0 / 14) + start;
      do {
        if ((double)d3_Time >= lim)
          sv_PopRequest = 1;
        cm_UpdateDamagePops();
        cm_ShowPartyTexts(cm_CurrentFight);
      } while (sv_RunFrame(cm_RunSceneTicks, cm_DialogFrameFlags | 0x8000) !=
               0);
    }
  }
}
/* 0x4e3620, clears the sound queue and plays the special track name (snd_PlaySpecialTrack), nothing in the replay mode */

void cm_PlaySpecialTrack(char *name) {
  if (cm_SkipEvents == 0) {
    snd_ClearQueue();
    snd_PlaySpecialTrack(name);
  }
}
/* 0x4e3640, ends the special track and restores the ambient sounds and the music volume (snd_EndSpecialTrack), nothing in the replay mode */

void cm_EndSpecialTrack(void) {
  if (cm_SkipEvents == 0)
    snd_EndSpecialTrack();
}
/* 0x4e3650, sets the object tables 0x5fb5b0 up with the two 0xc0 byte callbacks 0x512de0 / 0x512e40 (0x438e60) after 0x4fe350, then 0x5128d0 */

void cm_ApplySeason(void) {
  gm_ClockSeason(&ai_Time_rec);
  d3_ForEachObject2(d3_DefaultScene, 0, 0xc0, init_PlantTextureSetHook);
  d3_ForEachObject2(d3_DefaultScene, 0, 0xc0,
                    (void (*)(D3OBJECT *))init_TextureSetHook);
  init_SetSeasonTextures();
}
/* 0x4e36a0, resets the 16 cutscene records cm_CutInfos for the party m: each one fresh 1, ready / valid 0, recvFlag 1, no
   text, and the member's netId m->members[j] as its playerId (-1 without a party); for a fight (kind 3) the 16 entries
   of each of the first m->used records whose playerId is set are freed (charId -1, state 0) */

void cm_ResetCutInfos(G28REC *party) {
  int j, i, q;

  for (j = 0; j < 16; j++) {
    cm_CutInfos[j].fresh = 1;
    cm_CutInfos[j].valid = 0;
    cm_CutInfos[j].ready = 0;
    cm_CutInfos[j].recvFlag = 1;
    if (party != 0) {
      cm_CutInfos[j].playerId = party->members[j];
      if (party->kind == 3) {
        for (i = 0; i < party->used; i++) {
          if (cm_CutInfos[i].playerId == -1)
            continue;
          /* @original the playerId is tested twice: VC6 drops the second test, but the second reference
             makes playerId the row walk's base (cmp [esi]; lea eax,[esi+0x88]) */
          if (cm_CutInfos[i].playerId != -1) {
            for (q = 0; q < 16; q++) {
              cm_CutInfos[i].entries[q].charId = -1;
              cm_CutInfos[i].entries[q].state = 0;
            }
          }
        }
      }
    } else
      cm_CutInfos[j].playerId = -1;
    cm_CutInfos[j].text[0] = 0;
  }
}
/* 0x4e3750, 1 when every member of the party m has answered: no cutscene record of its first m->used ones is still fresh
   (as cm_ResetCutInfos left it) without being valid and with a player (playerId != -1); cm_RunSceneParty waits on it */

int cm_PartyAnswered(G28REC *party) {
  int i, ok;

  ok = 1;
  for (i = 0; i < party->used; i++) {
    if (cm_CutInfos[i].fresh != 0 && cm_CutInfos[i].valid == 0 &&
        cm_CutInfos[i].playerId != -1) {
      ok = 0;
      break;
    }
  }
  return ok;
}
/* the port's: cm_PartyAnswered for cm_RunSceneParty's waits, from the scene tick start on. Games that differ may run
   different votes (other office holders, other applicants): a member's answer that the other machine never sends
   would hold this machine in the wait and the other at its next sync, both for good. Once the server has said
   that the games differ (cm_GamesApart), the wait ends when every member had his answer time and more; never in
   a synced game */
static int cm_PartyWaitOver(G28REC *party, int start) {
  if (cm_PartyAnswered(party) != 0)
    return 1;
  if (cm_GamesApart == 0 || cm_SceneTicks - start <= (party->used + 2) * cm_SceneDuration)
    return 0;
  netsum_Trace("cm: party %d (kind %d): the games differ, the wait for its members' answers is given up", party->id,
               party->kind);
  return 1;
}
/* 0x4e37a0, shows the texts of the scene party m: every one of its used members' cutscene records
   (cm_CutInfos) that is valid and not yet announced (recvFlag) gets its text printed in the party's
   window, separated by "$A" */

void cm_ShowPartyTexts(G28REC *party) {
  CMCUTINFO *s;
  int i;

  s = cm_CutInfos;
  for (i = 0; i < party->used; i++, s++) {
    if (s->recvFlag == 0 && s->valid != 0) {
      d2_SetForm(party->window, 0);
      io_PrintText((intptr_t)s->text);
      io_PrintText((intptr_t)"$A");
      s->recvFlag = 1;
    }
  }
}
/* 0x4e3800, the highest index below n (1 ..) of the scene party m's members that is not -1; 0 without */

int cm_PrevPartyMember(G28REC *party, int n) {
  int i;

  for (i = n - 1; i > 0; i--)
    if (party->members[i] != -1)
      return i;
  return 0;
}
/* the port's: a member whom the party's host answers for (the computer callback cm_KindsArr[].askOther): a
   computer's character, and a human's whose player left the game (ai_HumanLeft), whom no machine answers for else,
   so the party waited for him for ever (the original ended the game at a leave) */
static int cm_HostAnswers(const AICHAR *c) { return !AICHAR_IS_HUMAN(c->kind) || ai_HumanLeft(c); }

/* 0x4e3830, runs the scene party m for the scene context ctx: the party's cutscene records are reset (cm_ResetCutInfos),
   the owner announces the scene ("cut_type:%i", message 0x11). In the local run (ai_GameFlags & GAME_SINGLE) every member's callback
   of the scene kind (cm_KindsArr[].askPlayer for a player's character, kind 6, .askOther for the others) fills his record and its
   text is shown. In the net run (& 4) the records are sent as the long message with cm_RequestSendCutInfo: with the kind's
   flag cm_KindsArr[].allAtOnce 1 the owner answers for the computer members, then each player for his own character, all at once;
   with 0 the members answer one after the other (a member once the one before him has answered, the owner the computer
   ones), until cm_PartyAnswered. The counter cm_ScenePartyRuns grows by one per run; the random seed is kept */

void cm_RunSceneParty(G28REC *party, void *ctx) {
  CMCUTTYPEMSG msg;
  CMCUTINFO next;
  int saved, i, me, prev, h, start;
  AICHAR *c;
  CMASK cb;

  saved = cut_GetRandSeed();
  cm_ResetCutInfos(party);
  if (ai_GameFlags & GAME_NETWORK) {
    if (party->host == ai_Chars[ai_PlayerId].netId && cm_SkipEvents == 0) {
      memset(&msg, 0, sizeof(msg));
      msg.party = party->id;
      sprintf(msg.text, "cut_type:%i", party->kind);
      cm_SendExSysMessage(CMSYS_PARTY_NOTICE, &msg);
    }
    if (cm_SkipEvents == 0)
      sv_SyncText(txt_Ptrs[TXT_OPTIONEN_NETZWERK_STATUS_SYNC]);
  }
  sv_SetStatusText("");
  if (ai_GameFlags & GAME_SINGLE) {
    for (i = 0; i < party->used; i++) {
      cm_PartyTurn = i;
      if (party->members[i] == -1)
        continue;
      cm_CutChar = gm_FindChar(party->members[i]);
      if (cm_CutChar == 0) {
        party->members[i] = -1;
        continue;
      }
      if (cm_CutChar->kind == 6) {
        cm_SceneDeadline = cm_SceneTicks + cm_SceneDuration;
        cm_SceneTimedOut = 0;
        cm_KindsArr[party->kind].askPlayer(&cm_CutInfos[i], ctx);
      } else {
        cb = cm_KindsArr[party->kind].askOther;
        if (cb != 0)
          cb(&cm_CutInfos[i], ctx);
      }
      d2_SetForm(party->window, 0);
      io_PrintText((intptr_t)cm_CutInfos[i].text);
      io_PrintText((intptr_t)"$A");
    }
  } else if (ai_GameFlags & GAME_NETWORK) {
    cm_CutChar = &ai_Chars[ai_PlayerId];
    if (cm_KindsArr[party->kind].allAtOnce == 1) {
      if (party->host == ai_Chars[ai_PlayerId].netId) {
        /* the owner answers for the computer members */
        for (i = 0; i < party->used; i++) {
          CMCUTINFO r;

          c = gm_FindChar(party->members[i]);
          /* @original an empty slot (-1) is skipped on its own, although the test below skips it
             too: VC6 threads this test away, but its load of members[i] keeps the members walk in
             esi over the tests and takes one scratch register step */
          if (c == 0 && party->members[i] == -1)
            continue;
          if (c == 0 || !cm_HostAnswers(c) || cm_CutInfos[i].valid != 0)
            continue;
          r = cm_CutInfos[i];
          cm_CutChar = c;
          cb = cm_KindsArr[party->kind].askOther;
          if (cb != 0)
            cb(&r, ctx);
          r.valid = 1;
          r.ready = 0;
          cm_SetLongMsg(0x35c, &r);
          h = cm_RequestSendCutInfo(c->netId, party->id);
          cm_AwaitSlot(h, CM_SCENE_FRAME);
          cm_ShowPartyTexts(party);
          sv_RunFrame(0, cm_DialogFrameFlags | 0x8000);
        }
      }
      /* each player answers for his own character */
      cm_CutChar = &ai_Chars[ai_PlayerId];
      for (i = 0; i < party->used; i++) {
        if (party->members[i] == cm_CutChar->netId) {
          CMCUTINFO r;

          r = cm_CutInfos[i];
          cm_SceneDeadline = cm_SceneTicks + cm_SceneDuration;
          cm_SceneTimedOut = 0;
          cm_KindsArr[party->kind].askPlayer(&r, ctx);
          r.valid = 1;
          r.ready = 0;
          cm_SetLongMsg(0x35c, &r);
          h = cm_RequestSendCutInfo(cm_CutChar->netId, party->id);
          cm_AwaitSlot(h, CM_SCENE_FRAME);
          break;
        }
      }
      start = cm_SceneTicks;
      while (cm_PartyWaitOver(party, start) == 0) {
        cm_ShowPartyTexts(party);
        sv_SetStatusText(txt_Ptrs[TXT_OPTIONEN_NETZWERK_STATUS_WAIT]);
        sv_RunFrame(0, cm_DialogFrameFlags | 0x8000);
      }
    } else if (cm_KindsArr[party->kind].allAtOnce == 0) {
      /* one after the other: the player's character answers once the member before him has */
      me = -1;
      prev = -1;
      for (i = 0; i < party->used; i++) {
        if (party->members[i] == ai_Chars[ai_PlayerId].netId) {
          me = i;
          break;
        }
      }
      if (me != -1)
        prev = cm_PrevPartyMember(party, me);
      start = cm_SceneTicks;
      while (cm_PartyWaitOver(party, start) == 0) {
        cm_ShowPartyTexts(party);
        sv_RunFrame(0, cm_DialogFrameFlags | 0x8000);
        if (me != -1 && (me == 0 || cm_CutInfos[prev].valid == 1) &&
            cm_CutInfos[me].valid == 0) {
          CMCUTINFO r;

          r = cm_CutInfos[me];
          cm_PartyTurn = me;
          cm_CutChar = gm_FindChar(party->members[me]);
          cm_ShowPartyTexts(party);
          cm_SceneDeadline = cm_SceneTicks + cm_SceneDuration;
          cm_SceneTimedOut = 0;
          cm_KindsArr[party->kind].askPlayer(&r, ctx);
          r.valid = 1;
          r.ready = 0;
          cm_SetLongMsg(0x35c, &r);
          h = cm_RequestSendCutInfo(cm_CutChar->netId, party->id);
          cm_AwaitSlot(h, CM_SCENE_FRAME);
          cm_ShowPartyTexts(party);
          sv_RunFrame(0, cm_DialogFrameFlags | 0x8000);
        }
        /* the owner answers for the first computer member whose turn it is */
        if (party->host == ai_Chars[ai_PlayerId].netId) {
          for (i = 0; i < party->used; i++) {
            c = gm_FindChar(party->members[i]);
            if (c == 0 || !cm_HostAnswers(c))
              continue;
            if (i != 0 && cm_CutInfos[cm_PrevPartyMember(party, i)].valid != 1)
              continue;
            if (cm_CutInfos[i].valid != 0)
              continue;
            next = cm_CutInfos[i];
            cm_PartyTurn = i;
            cm_CutChar = c;
            cb = cm_KindsArr[party->kind].askOther;
            if (cb != 0)
              cb(&next, ctx);
            next.valid = 1;
            next.ready = 0;
            cm_SetLongMsg(0x35c, &next);
            h = cm_RequestSendCutInfo(c->netId, party->id);
            cm_AwaitSlot(h, CM_SCENE_FRAME);
            break;
          }
        }
      }
      cm_ShowPartyTexts(party);
      sv_RunFrame(0, cm_DialogFrameFlags | 0x8000);
    }
  }
  cm_ScenePartyRuns = cm_ScenePartyRuns + 1;
  cut_RandSeed(saved);
}
/* 0x4e3fe0, switches the scene mode on: stops the clock (sv_SetClockOff), then pauses the
   animation of every character of ch_List whose flags bit 4 (+0x8c) is not set */

void cm_PauseSceneChars(void) {
  CHARACTER **pp;

  sv_SetClockOff(1);
  for (pp = ch_List; (int)pp < (int)(ch_List + CH_MAX); pp++) {
    if (*pp != 0 && !((*pp)->flags.bytes.lo & 4))
      ch_PauseAnim(*pp, 1);
  }
}
/* 0x4e4020, the reverse: the characters with the bit 4 get ch_PauseAnim(ch, 0) */

void cm_ResumeSceneChars(void) {
  CHARACTER **pp;

  sv_SetClockOff(0);
  for (pp = ch_List; (int)pp < (int)(ch_List + CH_MAX); pp++) {
    if (*pp != 0 && ((*pp)->flags.bytes.lo & 4))
      ch_PauseAnim(*pp, 0);
  }
}

/* 0x4e4060, runs the scene party m, the main function of the cutscenes: clears the scene state cm_SceneState and decides
   whether the scene is only skipped (cm_SkipEvents: flags 2 with no player's character among the members in the local run,
   or 0x4e4870 says so in the net run); unless skipped, fades to "BLACK", keeps the camera, the fog and the dirty rect,
   starts the scene timer 0x4e3210, disables the shown d2 objects and for a cinemascope party (flags 0x20) narrows the
   viewport to the letterbox. Opens the scene window "cutscenes\\announcement" (the trial: "cutscenes\\prozess_main"),
   seeds the random numbers with m->seed and calls the run function of the kind (cm_KindsArr[].run); then restores all of it,
   fades in again, and the owner gives every member's character back its scene party field (+0x20c = -1, a field
   message) */

void cm_ExecCutscene(G28REC *m) {
  G28REC *party = m;
  int ours, shown, panel;
  float savedSpeed;
  int savedFog, savedLowPoly;
  int rect[4];
  float pos[4], rot[4];
  char buf[0x200];
  int savedBox, i;
  AICHAR *c;
  unsigned int fl;

  savedSpeed = ch_SceneSpeedFactor;
  savedLowPoly = ch_LowPoly;
  ours = 0;
  shown = 0;
  savedFog = 0;
  panel = 0;
  sprintf(buf, "Exec Cutscene(Mainfunc start) <Type = %i> <id = %i",
          party->kind, party->id);
  rect[2] = d2_rRectDirty.right;
  rect[0] = d2_rRectDirty.left;
  rect[1] = d2_rRectDirty.top;
  rect[3] = d2_rRectDirty.bottom;
  cm_StoredScene = d3_CurrentScene;
  cmscene_SavedGroupNo = evt_NoGroup;
  cm_ScenePartyRuns = 0;
  cm_InitDamagePops();
  /* clang-format off */
  AI_ZERO_AT(&cm_SceneState, 0x480);
  /* clang-format on */
  cm_SkipEvents = 0;
  party->flags |= 4;
  if (sv_FrameMask & 0x200000)
    party->flags |= 0x40;
  cm_DialogFrameFlags = 0x717c6;
  if (party->flags & 0x40)
    cm_DialogFrameFlags = 0x716c6;
  if (ai_GameFlags & GAME_SINGLE) {
    /* ours: no player's character (kind 6) is a member */
    ours = 1;
    for (i = 0; i < party->used; i++) {
      if (party->members[i] != -1 &&
          (c = gm_FindChar(party->members[i])) != 0 && c->kind == AICHAR_PLAYER) {
        ours = 0;
        break;
      }
    }
    for (i = 0; i < party->used; i++) {
      if (party->members[i] != -1 &&
          (c = gm_FindChar(party->members[i])) != 0 && c->kind == AICHAR_PLAYER) {
        ours = 0;
        break;
      }
    }
    if (ours != 0 &&
        !party->flags & 2) /* as the original: (!flags) & 2, never true */
      return;
  }
  if (party->flags & 2) {
    if (ai_GameFlags & GAME_SINGLE) {
      if (ours != 0)
        cm_SkipEvents = 1;
    } else if ((ai_GameFlags & GAME_NETWORK) &&
               cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, party) == 0)
      cm_SkipEvents = 1;
  }
  if (cm_SkipEvents == 0) {
    fl = (sv_FrameMask & ~8) | 0x10080;
    cm_SceneFade = d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 1);
    while ((cm_SceneFade->flags & 4) == 0)
      sv_RunFrame(0, fl);
    pos[0] = sv_CamPos_arr.x;
    pos[1] = sv_CamPos_arr.y;
    pos[2] = sv_CamPos_arr.z;
    rot[0] = sv_ViewRotEntries.x;
    rot[1] = sv_ViewRotEntries.y;
    rot[2] = sv_ViewRotEntries.z;
    if (ai_GameFlags & GAME_SINGLE)
      cm_PauseSceneChars();
    tb_OpenFunction(cm_SceneTick, CM_SCENE_TICK_TICKS);
    savedFog = d3_FogByDistance;
    d3_FogByDistance = 0;
    ch_SceneSpeedFactor = CM_SCENE_SPEED_FACTOR;
    d3o_FogScale = 1.0f;
    ch_LowPoly = 0;
    d2_SetPointerSprite(0, 0);
    sv_ClearSelection();
    d2_ClearPointerItems();
    sv_ResetScreenClip();
    d2_TitleCopyArr[0] = 0;
    for (i = 0, shown = 0; i < 0x300; i++) {
      if (d2_Objs_ptr[i].type != 0 && d2_Objs_ptr[i].disabled == 0) {
        cm_DisabledObjsArr[shown] = i;
        d2_Objs_ptr[i].disabled = 1;
        shown++;
      }
    }
    d2_HidePicture(); /* tl:0x4d2571, the background picture (d2.c) */
    cm_ClearSceneChars();
    if (party->flags & 0x20) {
      /* the cinemascope letterbox: 75 (scaled) lines off the top and the bottom */
      cm_DialogFrameFlags &= ~0x100;
      d3_SetViewport((float)d2_ScreenWidth, d2_ScreenHVar - d2_ScreenScale * 150.0f, 0,
                     75.0f * d2_ScreenScale, d3_fZNear, d3_flFarZ, d3_ScaleXVal,
                     d2_ScreenWidth, d2_ScreenHVar);
      d2_rRectDirty.right = 0;
      d2_rRectDirty.left = d2_ScreenWidth;
      d2_rRectDirty.top = (int)(d2_ScreenScale * 75.0f);
      d2_rRectDirty.bottom = (int)(d2_ScreenHVar - d2_ScreenScale * 75.0f);
      if (sv_PanelEnabled != 0) {
        sv_SetPanelEnabled(0);
        panel = 1;
      } else
        panel = 0;
    }
  } else if (cm_CurrentFight == 0)
    cm_ResetCutInfos(party);
  savedBox = cm_TextBox;
  if (party->kind == 2)
    party->window = d2_OpenForm(0, 0, "cutscenes\\prozess_main");
  else if (party->flags & 0x20)
    party->window = d2_OpenForm(0, 0, "cutscenes\\announcement_cinemascope");
  else
    party->window = d2_OpenForm(0, 0, "cutscenes\\announcement");
  cm_TextBox = party->window;
  d2_PlaceMainWindow(cm_TextBox, 3);
  if (cm_SkipEvents != 0)
    d2_SetViewEnabled(cm_TextBox, 0);
  cut_RandSeed(party->seed);
  sprintf(buf, "Exec Cutscene(Mainfunc) <Type = %i>", party->kind);
  cm_CurrentFight = party;
  cm_KindsArr[party->kind].run(party);
  d2_CloseView(party->window);
  cm_TextBox = savedBox;
  if (cm_SkipEvents == 0) {
    cm_DeleteSceneChars();
    ch_LowPoly = savedLowPoly;
    if (ai_GameFlags & GAME_SINGLE)
      cm_ResumeSceneChars();
    cm_SceneDuration = 10;
    tb_CloseFunction(cm_SceneTick);
    for (i = 0; i < shown; i++)
      d2_Objs_ptr[cm_DisabledObjsArr[i]].disabled = 0;
    if ((party->flags & 0x20) &&
        (!(party->flags & 0x40) || (party->flags & 1))) {
      d3_SetViewport((float)(sv_ViewRectRight - sv_ViewRectLeft),
                     (float)(sv_ViewRectBottom - sv_ViewRectTop),
                     (float)sv_ViewRectLeft, (float)sv_ViewRectTop, d3_fZNear,
                     d3_flFarZ, d3_ScaleXVal, d2_ScreenWidth, d2_ScreenHVar);
      d2_rRectDirty.right = rect[2];
      d2_rRectDirty.left = rect[0];
      d2_rRectDirty.top = rect[1];
      d2_rRectDirty.bottom = rect[3];
      if (panel != 0 && !(party->flags & 0x40)) {
        sv_SetPanelEnabled(1);
        sv_RedrawScreen();
      }
    }
    d3if_SelectScene(cm_StoredScene, 0);
    if (d3_Sky != 0)
      d3sky_Init(d3_Sky, 1);
    sv_CamPos_arr.x = pos[0];
    sv_CamPos_arr.y = pos[1];
    sv_CamPos_arr.z = pos[2];
    sv_ViewRotEntries.x = rot[0];
    sv_ViewRotEntries.y = rot[1];
    sv_ViewRotEntries.z = rot[2];
    d3_SetFogSet(0, 1, 0);
    d3_FogByDistance = savedFog;
    ch_SceneSpeedFactor = savedSpeed;
    if (ai_PlayerBuilding == 0 && ai_FallbackBuilding == 0)
      d3o_FogScale = 1.0 - (ai_GfxFog.word & 0xff) * 0.01;
    init_SetDetailLevel(d3_Terrain, 0);
    d3if_Prerender(1);
    if (cm_SceneFade != 0) {
      d2_ReleaseFade(cm_SceneFade);
      cm_SceneFade = 0;
      d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 10);
    }
  }
  cm_ResetCutInfos(party);
  /* the port's: the links to the party (AICHAR.partyId) stay until its end (cm_EndParty). The original's host sent
     -1 for each member's at his cutscene's end and every machine for the host's at its own (0x4e480a), so a
     machine still in the cutscene, or the host in another party by then, lost the link */
  if (party->host == ai_Chars[ai_PlayerId].netId) {
    for (i = 0; i < 16; i++) {
      cm_CutInfos[i].ready = 0;
      cm_CutInfos[i].fresh = 0;
      cm_CutInfos[i].valid = 0;
    }
  }
  cm_CurrentFight = 0;
  evt_NoGroup = cmscene_SavedGroupNo;
}
/* 0x4e4870, 1 when the character id is one of the scene party m's members and still exists */

int cm_IsPartyMember(int id, G28REC *party) {
  int i, n;

  n = party->used;
  for (i = 0; i < n; i++) {
    if (party->members[i] == id) {
      if (gm_FindChar(id) != 0)
        return 1;
      break;
    }
  }
  return 0;
}
/* 0x4e48b0, sends the note text (and the second text extra, joined after it, textFlags bit 0x10) about the party b to
   the character a as a long message (0x1c, kind 0x11, text id 0x5ec): with it the party's building b->thing, the party's
   id and the object id of the building's main room (of a home: its object of type 0xfd), -1 without; textFlags 0xe
   when the party's flags have bit 0x10 and it has a building, else 0xc */

void cm_SendPartyNote(AICHAR *a, G28REC *b, char *text, char *extra) {
  G28REC *party = b;
  CMNOTE note;
  AIBLD *bld;
  AIOBJ *o;
  int len;

  memset(&note.head, 0, sizeof(note.head));
  note.head.type = HE_MESSAGEBOX;
  note.head.fromId = -1;
  note.head.flags = 9;
  note.head.to = a->netId;
  note.head.arg[0] = 0x5ec;
  if (party->thing != -1 && (party->flags & 0x10))
    note.head.textFlags = 0xe;
  else
    note.head.textFlags = 0xc;
  note.head.arg[1] = party->thing;
  note.head.arg[3] = party->id;
  note.head.arg[2] = -1;
  if (party->thing != -1) {
    bld = gm_FindBuildingById(party->thing);
    if (bld != 0) {
      if (gm_IsCountrySite(bld) == 0) {
        o = gm_GetGebaeudeHauptraum(bld);
        if (o != 0)
          note.head.arg[2] = o->objId;
      } else {
        o = gm_Query(bld->objList, 1, 0, ob_AUSSEN_RAUM);
        if (o != 0)
          note.head.arg[2] = o->objId;
      }
    }
  }
  strcpy(note.text, text);
  len = strlen(note.text) + 1;
  if (extra != 0 && *extra != 0) {
    memcpy(note.text + len, extra, strlen(extra) + 1);
    note.head.textFlags |= 0x10;
    len += strlen(extra) + 1;
  }
  /* the port's: from the parties' checks, which run on every machine (cm_DecideParties), a notice (he.c he_Notice) */
  if (ai_InShared())
    cm_MakeNoticeEvent(&note.head, note.text);
  else
    cm_SendLongMessageText(&note.head, len, note.text);
}
/* The port's shared lifetime: a party record is alike on every machine at every message point. The original's
   machines each kept their own: the owner postponed it in place, the master took over an ownerless one in place, a
   machine that did not run it dropped it at its time and one that ran it at its cutscene's end, so the shared
   handlers that look for it (he_c.c's ambush, raids and kill, he_person.c's raid and gathering, the gang's
   cm_FindPartyOfKind) saw it gone on one machine and running on another. Now its decisions before its time run in the
   minute step on every machine (cm_DecideParties), the end goes as a message (CMSYS_PARTY_END); a machine done with a
   party keeps its record until the end arrives, and the cutscene runs on a copy (cm_RunParty), which the end does not
   touch. What stays this machine's own: whether it runs the cutscene (G28REC.done, he_c.c's invitation sets it), the
   run, and this state. */
enum {
  CM_CHECK_IDLE,  /* not done with here */
  CM_CHECK_DONE,  /* ran here or not run here: the record waits for its end */
  CM_CHECK_ENDED  /* its end (CMSYS_PARTY_END) went out from here */
};
typedef struct CMPARTYCHECK {
  int id;    /* the party's id when the stage began: a record cleared or loaded since drops it */
  int stage; /* CM_CHECK_* */
} CMPARTYCHECK;
static CMPARTYCHECK cm_PartyChecks[CM_PARTY_RECORDS];
/* the copy a cutscene runs on (cm_RunParty): its record can end meanwhile */
static G28REC cm_RunRecord;
/* the parties whose end came before this machine ran them (cm_PartyEndArrived); id -1: free */
static G28REC cm_OwedParties[CM_PARTY_RECORDS];

/* cm_UpdateParties' times (the original's numbers) */
#define CM_PARTY_SOON_MINUTES 60  /* the owner asks cm_CutsceneReady within the hour before the party's time */
#define CM_PARTY_AGAIN_MINUTES 5  /* CM_READY_AGAIN's postponement */
#define CM_PARTY_LATER_MINUTES 30 /* CM_READY_LATER's */
#define CM_PARTY_NIGHT_HOUR 22    /* a postponement to this hour or later goes on by CM_PARTY_NIGHT_HOURS */
#define CM_PARTY_NIGHT_HOURS 9

/* cm_CutsceneReady's answers, the original's */
#define CM_READY_AGAIN (-1) /* the master changed: asked again in 5 minutes */
#define CM_READY_LATER 0    /* a member is in another party, or the ready was refused: again in 30 minutes */
#define CM_READY_GO 1

/* 0x4e4a50, "cut_CheckMaster": 1 when the scene party m's host is one of its members; else the first member
   of kind 6 / 7 that still exists (as long as none was found, 16 slots) becomes the new host: the log
   "new master for id %i => %i" and a request (cm_SendMasterChange); 0 then. The log "invalid master for id %i"
   comes first. The port's: the request applies in place (cm_DecideParties), where the original waited for its
   answer with polls. */

int cm_CheckMaster(G28REC *party) {
  char buf[0x80];
  AICHAR *c;
  int flag, i;

  if (cm_IsPartyMember(party->host, party) == 0) {
    flag = 1;
    c = gm_FindChar(party->host);
    sprintf(buf, "cut_CheckMaster(): invalid master for id %i", party->id);
    for (i = 0; i < 0x10 && flag != 0; i++) {
      if (party->members[i] != -1) {
        c = gm_FindChar(party->members[i]);
        if (c != 0 && AICHAR_IS_HUMAN(c->kind))
          flag = 0;
      }
    }
    if (c != 0 && c->netId != party->host) {
      sprintf(buf, "cut_CheckMaster(): new master for id %i => %i", party->id,
              c->netId);
      cm_SendMasterChange(party, c);
      return 0;
    }
  }
  return 1;
}
/* 0x4e4b50, "cut_CutsceneReady": whether the party m can start. On its owner's side (flags bit 7 clear) every member that is
   gone, or a player's character (kind 6 / 7) still in another party, is sent request 0x2a and the last request is waited
   for; on the other side such a member makes 0. Then the owner is checked (cm_CheckMaster, -1 when it had to change) and the
   party's id with its 16 members goes out as message 0x59: 0 when the answer is 2, else 1.
   The port's: each request applies in place (cm_DecideParties), where the original waited for its answer */

int cm_CutsceneReady(G28REC *party) {
  int buf[0x12];
  int i, h;
  AICHAR *c;

  if (!(party->flags & 0x80)) {
    for (i = 0; i < party->used; i++) {
      if (party->members[i] == -1)
        continue;
      c = gm_FindChar(party->members[i]);
      if (c == 0 || (c->partyId != -1 && c->partyId != party->id &&
                     AICHAR_IS_HUMAN(c->kind)))
        cm_SendLeaveParty(party->id, party->members[i]);
    }
  } else {
    for (i = 0; i < party->used; i++) {
      if (party->members[i] == -1)
        continue;
      c = gm_FindChar(party->members[i]);
      if (c != 0 && c->partyId != -1 && c->partyId != party->id &&
          AICHAR_IS_HUMAN(c->kind))
        return CM_READY_LATER;
    }
  }
  if (cm_CheckMaster(party) == 0)
    return CM_READY_AGAIN;
  memset(buf, 0, sizeof(buf));
  buf[0] = party->id;
  memcpy(buf + 1, party->members, sizeof(party->members));
  cm_BeginGroup("cut_CutsceneReady");
  h = cm_SendCutsceneReady(buf);
  cm_EndGroup("cut_CutsceneReady");
  return cm_GetSlotState(h) != CM_SLOT_REFUSED;
}
/* the port's: 1 when this machine sends the party's end: the host's while the host is a player's character in the
   game, else the master's (as for an ownerless party); every machine of a network game answers alike */
static int cm_EndsParty(G28REC *p) {
  AICHAR *c;

  if (GAME_SOLO())
    return 1;
  c = p->host != -1 ? gm_FindChar(p->host) : 0;
  if (c != 0 && AICHAR_IS_HUMAN(c->kind) && p->host != cm_LeftPlayerId)
    return p->host == ai_Chars[ai_PlayerId].netId;
  return cm_IsDayMaster();
}
/* the port's: this machine is done with the party p (k CM_CHECK_DONE); the end goes out when it is this machine's */
static void cm_PartyDoneHere(G28REC *p, CMPARTYCHECK *k) {
  int arg[CMSYS_ARGS];

  if (k->stage != CM_CHECK_DONE || cm_EndsParty(p) == 0)
    return;
  memset(arg, 0, sizeof(arg));
  arg[CMSYS_PARTY_ID] = p->id;
  cm_SendExSysMessage(CMSYS_PARTY_END, arg);
  k->stage = CM_CHECK_ENDED;
}
/* the port's: the owner postpones the party p by the minutes (CM_PARTY_NIGHT_HOUR: by the night's hours more) */
static void cm_SendPostpone(G28REC *p, int minutes) {
  int arg[CMSYS_ARGS];
  AITIME t;

  t = p->time;
  gm_AddTime(&t, 0, minutes, 0);
  if (t.hour >= CM_PARTY_NIGHT_HOUR)
    gm_AddTime(&t, CM_PARTY_NIGHT_HOURS, 0, 0);
  memset(arg, 0, sizeof(arg));
  arg[CMSYS_PARTY_ID] = p->id;
  memcpy(&arg[CMSYS_PARTY_AT], &t, sizeof(t));
  cm_SendExSysMessage(CMSYS_PARTY_POSTPONE, arg);
}
/* the port's: runs the cutscene of the party p on a copy (cm_RunRecord) */
static void cm_RunParty(G28REC *p) {
  cm_RunRecord = *p;
  cm_ExecCutscene(&cm_RunRecord);
}

G28REC *cm_RunningCopy(int id) {
  if (cm_CurrentFight == &cm_RunRecord && cm_RunRecord.id == id)
    return &cm_RunRecord;
  return 0;
}

int cm_PartyIsOurs(int id) {
  G28REC *p = cm_CurrentFight != 0 ? cm_CurrentFight : cm_PartyById(id);

  return p != 0 && p->id == id && cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, p) != 0;
}
/* the port's: 1 when this machine would still run the party p's cutscene (cm_UpdateParties' decision, without its
   writes) */
static int cm_PartyOwed(G28REC *p) {
  AITIME soon;

  if (p->used == 0 || (p->flags & 5))
    return 0;
  soon = p->time;
  gm_AddTime(&soon, 0, -CM_PARTY_SOON_MINUTES, 0);
  if (gm_CompareTime(&ai_Time_rec, &soon) <= 0)
    return 0;
  if (p->done != 0)
    return 1;
  if (gm_CompareTime(&ai_Time_rec, &p->time) <= 0)
    return 0;
  if (cm_KindsArr[p->kind].check == 0)
    return 1;
  if (cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, p) != 0 && (p->flags & 0x80))
    return ai_Chars[ai_PlayerId].partyId == p->id;
  return p->host == ai_Chars[ai_PlayerId].netId && (p->flags & 2);
}
int cm_PartyStageHere(const G28REC *p) {
  const CMPARTYCHECK *k = &cm_PartyChecks[p - cm_Parties_arr];
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++)
    if (cm_OwedParties[i].id == p->id)
      return CM_CHECK_ENDED + 1;
  return k->id == p->id ? k->stage : CM_CHECK_IDLE;
}
/* the port's: the cutscenes owed (cm_OwedParties), as the original ran them from its own record after the others
   dropped theirs */
static void cm_RunOwedParties(void) {
  unsigned int *rng;
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    if (cm_OwedParties[i].id == -1)
      continue;
    sv_QuickJump.panelFlag = 0;
    if (cm_RunsShared(&cm_OwedParties[i])) {
      /* presentation only, on some machines: its draws leave the game's rand() alone (sv_RunFrame's ticks draw
         from it still) */
      rng = rng_ScopeBegin(rng_PresState());
      cm_Presenting = 1;
      cm_RunParty(&cm_OwedParties[i]);
      cm_Presenting = 0;
      rng_ScopeEnd(rng);
      netsum_Trace("party %d (kind %d) shown", cm_OwedParties[i].id, cm_OwedParties[i].kind);
    } else
      cm_RunParty(&cm_OwedParties[i]);
    cm_OwedParties[i].id = -1;
  }
}

int cm_PartyPostponeArrived(const int *arg) {
  G28REC *p;

  p = cm_PartyById(arg[CMSYS_PARTY_ID]);
  if (p == 0)
    return 0;
  memcpy(&p->time, &arg[CMSYS_PARTY_AT], sizeof(p->time));
  return 1;
}

int cm_PartyEndArrived(const int *arg) {
  G28REC *p;
  CMPARTYCHECK *k;
  int i;

  p = cm_PartyById(arg[CMSYS_PARTY_ID]);
  if (p == 0)
    return 0;
  k = &cm_PartyChecks[p - cm_Parties_arr];
  if ((k->id != p->id || (k->stage != CM_CHECK_DONE && k->stage != CM_CHECK_ENDED)) && cm_PartyOwed(p)) {
    for (i = 0; i < CM_PARTY_RECORDS && cm_OwedParties[i].id != -1; i++)
      ;
    if (i < CM_PARTY_RECORDS)
      cm_OwedParties[i] = *p;
  }
  return cm_EndParty(p->id);
}
/* the port's: the party p's decisions before its time, cm_UpdateParties' part that changes the record: an ownerless
   party gets the first player still playing's character (the original: the master's player, cm_NetFlags &
   CM_NET_MASTER, or single player's); within the hour before its time the owner asks cm_CutsceneReady (-1: again in 5
   minutes, 0: in 30, from 22 o'clock on 9 hours later) and the kind's check (cm_KindsArr[].check; 0 cancels the
   party, message 0x58). The original asked on the owner's machine: the owner is a human still in the game. */
static void cm_DecideParty(G28REC *p) {
  AICHAR *h;
  AITIME soon;
  int ready;

  if (p->used == 0 || (p->flags & 5))
    return;
  if (p->host == -1 && (h = ai_FirstHomePlayer()) != 0)
    cm_SendMasterChange(p, h);
  h = p->host != -1 ? gm_FindChar(p->host) : 0;
  soon = p->time;
  gm_AddTime(&soon, 0, -CM_PARTY_SOON_MINUTES, 0);
  if (h == 0 || !AICHAR_IS_HUMAN(h->kind) || ai_HumanLeft(h) || p->state != 0 ||
      gm_CompareTime(&ai_Time_rec, &soon) <= 0)
    return;
  ready = cm_CutsceneReady(p);
  if (ready == CM_READY_AGAIN)
    cm_SendPostpone(p, CM_PARTY_AGAIN_MINUTES);
  else if (ready == CM_READY_LATER)
    cm_SendPostpone(p, CM_PARTY_LATER_MINUTES);
  else if (cm_KindsArr[p->kind].check != 0 && cm_KindsArr[p->kind].check(p) == 0)
    cm_SendCancelParty(p->id);
}

/* the used party with the lowest id above `after` and below `below`, 0 none */
static G28REC *cm_NextPartyById(int after, int below) {
  G28REC *p, *best = 0;
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    p = &cm_Parties_arr[i];
    if (p->id == -1 || p->id <= after || p->id >= below)
      continue;
    if (best == 0 || p->id < best->id)
      best = p;
  }
  return best;
}

/* The port's shared run of a party: every machine opens it in the minute step once its time has passed and takes
   the members' answers until it ends, then resolves it in place (a member without an answer gets his default) and
   ends it. A kind that asks nothing ends in the minute step after the opening. A kind that asks waits for the humans
   it asks, fixed at the opening, and ends in a tick's step (cm_PartyRunsTick) once each is done or its deadline in
   the game's ticks has passed, whatever the game's speed. Its cutscene is presentation only, run from a copy
   (cm_OwedParties) where the original ran it (cm_PartyOwed). The kinds that run so are cm_SharedKinds'; the others
   still end by CMSYS_PARTY_END after a machine's cutscene. What the original asked a player in the cutscene is asked
   while the run is open, on the machine of the player who answers (the kind's ask), and goes out as an input
   (CMSYS_PARTY_ANSWER) that every machine takes into the run's answers; a kind that asks in its cutscene shows it
   then, not after the end. */
typedef struct CMSHAREDKIND {
  void (*resolve)(G28REC *p); /* the party's bookings, from the original's run function */
  /* the answer slots of the humans the kind asks, a bit each, and *ticks their time; 0 none: no question */
  unsigned (*asked)(G28REC *p, unsigned *ticks);
  void (*open)(G28REC *p); /* the bookings that need no answer, when the run opens; 0 none */
  void (*ask)(G28REC *p);  /* the questions, on a machine whose player answers; 0 none */
  int shownAtEnd;          /* 1: the cutscene is shown after the end, 0: ask shows it */
  /* a kind that asks in phases: takes the open phase's answers when it is due, with cm_Random on the run's
     generator; 1 when another phase follows (r->phase set to it), 0 when the run ends. 0 none: one phase */
  int (*next)(G28REC *p, CMPARTYRUN *r);
  int (*busy)(const G28REC *p); /* 1 while its phase waits for more than its answers (a fight's simulation); 0 none */
} CMSHAREDKIND;
/* a question's time in the council, the trial and the auction: the original's dialogs there closed themselves after
   1500 of d3_Time's ticks, 21 s (cm_AskDeposeVote, cm_AskElectVote, cm_TrialAskPlayer, cm_AuctionAskPlayer:
   cm_DialogTimer) */
#define CM_VOTE_TICKS 0x5dc
/* the cutscenes before their question, as cm_RunDeath and cm_RunBirth play them unless a click ends a pause: their
   pauses in ms (cm_RunSceneTicksOrClick) and the death's fog in ticks; 2647 and 1036 ticks */
#define CM_DEATH_SCENE_TICKS (CM_MS_TICKS(0xbb8 + 0x2af8 + 0x2cec) + 0x339)
#define CM_BIRTH_SCENE_TICKS CM_MS_TICKS(0x1964 + 0x3e8 + 0x1b58)
/* the death's and the birth's questions had no limit in the original, where single player's clock stood and the
   network game's session waited for them; a shared run cannot wait for good: 2 minutes */
#define CM_QUESTION_TICKS CM_MS_TICKS(120000)
/* an answer's way to every machine: at most the longest lookahead (src/zig/server/frame.zig lookahead_max_ms) */
#define CM_ANSWER_MARGIN_TICKS CM_MS_TICKS(1000)

/* the council asks each human member the votes of his column (cm_CouncilQuestions), 21 s each, all of them by the
   time the most asked one has answered his */
static unsigned cm_CouncilAsked(G28REC *p, unsigned *ticks) {
  CMCOUNCILQ q[6];
  AICHAR *c;
  unsigned asked = 0;
  int i, n, most = 0;

  for (i = 0; i < p->used && i < CM_PARTY_ANSWERS; i++) {
    c = gm_FindChar(p->members[i]);
    if (!cm_HumanPlaying(c) || (n = cm_CouncilQuestions(c, q)) == 0)
      continue;
    asked |= 1u << i;
    if (n > most)
      most = n;
  }
  *ticks = (unsigned)most * CM_VOTE_TICKS + CM_ANSWER_MARGIN_TICKS;
  return asked;
}
/* a trial's phase asks the members its question is for, while they play, 21 s */
static unsigned cm_TrialAsked(G28REC *p, unsigned *ticks) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];
  unsigned slots, asked = 0;
  int i;

  *ticks = CM_VOTE_TICKS + CM_ANSWER_MARGIN_TICKS;
  if (cm_TrialOf(p)->called)
    return 0;
  slots = cm_TrialSlots(p, r->phase);
  for (i = 0; i < 6; i++)
    if ((slots >> i & 1) && cm_HumanPlaying(gm_FindChar(p->members[i])))
      asked |= 1u << i;
  return asked;
}
/* a duel's phase asks each duellist while he plays, 10.5 s after its scene showed the phase before */
static unsigned cm_DuelAsked(G28REC *p, unsigned *ticks) {
  unsigned asked = 0;
  int s;

  *ticks = cm_DuelSceneTicks(cm_DuelOf(p), cm_PartyRuns[p - cm_Parties_arr].phase) + CM_DUEL_TICKS +
           CM_ANSWER_MARGIN_TICKS;
  if (cm_DuelOf(p)->called)
    return 0;
  for (s = 0; s < 2; s++)
    if (cm_HumanPlaying(gm_FindChar(p->members[s])))
      asked |= 1u << s;
  return asked;
}
/* an auction's round asks each human bidder still in who can pay the price (cm_AuctionAskPlayer), 21 s */
static unsigned cm_AuctionAsked(G28REC *p, unsigned *ticks) {
  CMAUCTIONRUN *a = cm_AuctionOf(p);
  AICHAR *c;
  unsigned asked = 0;
  int i;

  *ticks = CM_VOTE_TICKS + CM_ANSWER_MARGIN_TICKS;
  if (a->done != 0)
    return 0;
  for (i = 0; i < p->used && i < 8; i++) {
    c = gm_FindChar(p->members[i]);
    if (a->req.bids[i] != -1 && cm_CouncilPresent(c) && cm_HumanPlaying(c) &&
        gm_CharCash(c) >= a->req.price)
      asked |= 1u << i;
  }
  return asked;
}
/* the death and the birth ask their host (members[0]: the dead person, the parent) in the cutscene, which is done
   when its question is (cm_AnswerDone) */
static unsigned cm_DeathAsked(G28REC *p, unsigned *ticks) {
  *ticks = CM_DEATH_SCENE_TICKS + CM_QUESTION_TICKS + CM_ANSWER_MARGIN_TICKS;
  return cm_HumanPlaying(gm_FindChar(p->members[0])) ? 1u : 0u;
}
static unsigned cm_BirthAsked(G28REC *p, unsigned *ticks) {
  *ticks = CM_BIRTH_SCENE_TICKS + CM_QUESTION_TICKS + CM_ANSWER_MARGIN_TICKS;
  return cm_HumanPlaying(gm_FindChar(p->members[0])) ? 1u : 0u;
}
/* a shared run's cutscene is this machine's: a pending party's (flags 1, the council's, which the original ran at
   the round's start, ai_RunPendingParties) for each member, another's as cm_PartyOwed */
static int cm_SharedOwed(G28REC *p) {
  if (p->flags & 1)
    return p->used != 0 && cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, p) != 0;
  return cm_PartyOwed(p);
}
/* a kind that asks in its cutscene shows it while the run is open, where the original ran it */
static void cm_AskInCutscene(G28REC *p) {
  if (cm_SharedOwed(p))
    cm_RunParty(p);
}
/* the duel's cutscene on a duellist's machine while its run is open, once: it asks there in phases (cm_RunDuel) */
static int cm_DuelScenePlayed = -1;

static void cm_AskDuel(G28REC *p) {
  if (cm_DuelScenePlayed == p->id || !cm_SharedOwed(p))
    return;
  cm_DuelScenePlayed = p->id;
  cm_RunParty(p);
}
/* a fight's start dialog: the scene's intro (Kampf_Intro_Fluege, as it plays) before it. The original's dialog had no
   limit; a shared run cannot wait for good: 2 minutes */
#define CM_FIGHT_INTRO_TICKS CM_MS_TICKS(CM_FIGHT_INTRO_MS)
/* a fight's run: phase 0 its start dialog, asking every human member playing (the attacker and a raided defender
   answer, the others go on), phase 1 the fight, which waits for its simulation's end (cm_FightBusy), phase 2 the end
   dialog's capture, asking the attacker. The original's end dialog had no limit either: 2 minutes */
static unsigned cm_FightAsked(G28REC *p, unsigned *ticks) {
  unsigned asked = 0;
  int i, phase = cm_PartyRuns[p - cm_Parties_arr].phase;

  if (phase == CM_FIGHT_PHASE_RUN) {
    *ticks = CM_FIGHT_TIME * CM_SCENE_TICK_TICKS + CM_ANSWER_MARGIN_TICKS;
    return 0;
  }
  if (phase == CM_FIGHT_PHASE_CAPTURE) {
    *ticks = CM_QUESTION_TICKS + CM_ANSWER_MARGIN_TICKS;
    return cm_HumanPlaying(gm_FindChar(p->members[0])) ? 1u : 0u;
  }
  *ticks = CM_FIGHT_INTRO_TICKS + CM_QUESTION_TICKS + CM_ANSWER_MARGIN_TICKS;
  if (!cm_FightIsShared(p->id))
    return 0;
  for (i = 0; i < p->used && i < CM_PARTY_ANSWERS; i++)
    if (p->members[i] != -1 && cm_HumanPlaying(gm_FindChar(p->members[i])))
      asked |= 1u << i;
  return asked;
}
static void cm_OpenFight(G28REC *p) { cm_FightOpen(p); }

static int cm_NextFight(G28REC *p, CMPARTYRUN *r) {
  if (r->phase == CM_FIGHT_PHASE_START) {
    if (cm_FightSettle(p, r->answers))
      return 0;
    cm_FightBegin(p);
    r->phase = CM_FIGHT_PHASE_RUN;
    return 1;
  }
  if (r->phase == CM_FIGHT_PHASE_RUN && cm_FightCaptures(p)) {
    r->phase = CM_FIGHT_PHASE_CAPTURE;
    return 1;
  }
  cm_FightFinish(p, r->phase == CM_FIGHT_PHASE_CAPTURE ? r->answers[0] : CM_NO_ANSWER);
  return 0;
}
static void cm_ResolveFight(G28REC *p) { cm_FightClose(p); }

/* the fight's cutscene on a member's machine while its run is open, once: it asks the start dialog there */
static int cm_FightScenePlayed = -1;

static void cm_AskFight(G28REC *p) {
  if (cm_FightScenePlayed == p->id || !cm_FightIsShared(p->id) ||
      cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, p) == 0)
    return;
  cm_FightScenePlayed = p->id;
  cm_RunParty(p);
}
static const CMSHAREDKIND cm_SharedKinds[CM_SCENE_KINDS] = {
    [0] = {cm_ResolveNothing, 0, 0, 0, 1},
    [1] = {cm_ResolveCouncil, cm_CouncilAsked, 0, cm_AskCouncil, 1},
    [2] = {cm_ResolveTrial, cm_TrialAsked, cm_OpenTrial, cm_AskTrial, 1, cm_NextTrial},
    [CM_PARTY_FIGHT] = {cm_ResolveFight, cm_FightAsked, cm_OpenFight, cm_AskFight, 0, cm_NextFight, cm_FightBusy},
    [CM_PARTY_DUEL] = {cm_ResolveDuel, cm_DuelAsked, cm_OpenDuel, cm_AskDuel, 0, cm_NextDuel},
    [5] = {cm_ResolveExecution, 0, 0, 0, 1},
    [CM_PARTY_WEDDING] = {cm_ResolveWedding, 0, 0, 0, 1},
    [7] = {cm_ResolveBirth, cm_BirthAsked, cm_OpenBirth, cm_AskInCutscene, 0},
    [8] = {cm_ResolveDeath, cm_DeathAsked, cm_OpenDeath, cm_AskInCutscene, 0},
    [9] = {cm_ResolveBankruptcy, 0, 0, 0, 1},
    [10] = {cm_ResolveAuction, cm_AuctionAsked, cm_OpenAuction, cm_AskAuction, 1, cm_NextAuction},
    [11] = {cm_ResolveSale, 0, 0, 0, 1},
};

int cm_RunsShared(const G28REC *p) {
  return p->kind < CM_SCENE_KINDS && cm_SharedKinds[p->kind].resolve != 0;
}


/* the run's answer of the slot while it is open, CM_NO_ANSWER else */
static int cm_PartyAnswer(const G28REC *p, int slot) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];

  if (r->id != p->id || r->stage != CM_RUN_OPEN || slot < 0 || slot >= CM_PARTY_ANSWERS)
    return CM_NO_ANSWER;
  return r->answers[slot];
}
/* 1 while the party record p still holds the party id and its run is open */
static int cm_RunStillOpen(const G28REC *p, int id) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];

  return p->id == id && r->id == id && r->stage == CM_RUN_OPEN;
}
/* a player's input to the open run of the party p, on every machine when it arrives (cm_PartyAnswerArrived): the
   bits mask of the answer slot become value's (slot CM_NO_SLOT: none), and with done the answer slot done is done */
static void cm_SendPartyInput(const G28REC *p, int slot, int value, int mask, int done) {
  int arg[CMSYS_ARGS];

  memset(arg, 0, sizeof(arg));
  arg[CMSYS_PARTY_ID] = p->id;
  arg[CMSYS_ANSWER_SLOT] = slot;
  arg[CMSYS_ANSWER_VALUE] = value;
  arg[CMSYS_ANSWER_MASK] = mask;
  arg[CMSYS_ANSWER_DONE] = done + 1;
  arg[CMSYS_ANSWER_PHASE] = cm_PartyRuns[p - cm_Parties_arr].phase;
  netsum_Trace("party %d: answer %d sent, %08x of %08x, %d done", p->id, slot, value, mask, done);
  cm_SendExSysMessage(CMSYS_PARTY_ANSWER, arg);
}
static void cm_SendPartyAnswer(const G28REC *p, int slot, int value, int mask) {
  cm_SendPartyInput(p, slot, value, mask, CM_NO_SLOT);
}
/* the answer to the party id from its cutscene, which runs on a copy: sent while its run is open */
void cm_AnswerParty(int id, int slot, int value, int mask) {
  G28REC *p = cm_PartyById(id);

  if (p != 0 && cm_RunStillOpen(p, id))
    cm_SendPartyAnswer(p, slot, value, mask);
}
/* this machine's player is done with the questions of the party id: his answer slot, while its run is open */
void cm_AnswerDone(int id) {
  G28REC *p = cm_PartyById(id);
  int slot;

  if (p != 0 && cm_RunStillOpen(p, id) && (slot = cm_AnswerSlot(p, ai_Chars[ai_PlayerId].netId)) != -1)
    cm_SendPartyInput(p, CM_NO_SLOT, 0, 0, slot);
}
/* the party id each record's questions were asked for here (cm_AskOpenParties), -1 none, and their phase */
static int cm_AskedHere[CM_PARTY_RECORDS];
static int cm_AskedPhase[CM_PARTY_RECORDS];
static int cm_AskingNow;

/* the party whose question this machine's player has open (cm_QuestionBegin), -1 none, and the frame depth its
   dialogs start above */
static int cm_QuestionParty = -1;
static int cm_QuestionDepth;

/* a question is asked only while its party's run is open: 0 when it has ended */
int cm_QuestionBegin(int id) {
  G28REC *p = cm_PartyById(id);

  if (p == 0 || !cm_RunStillOpen(p, id))
    return 0;
  cm_QuestionParty = id;
  cm_QuestionDepth = sv_FrameDepth;
  return 1;
}
/* 0 once its run ended: its dialogs were closed then (cm_CloseQuestion), the answer that counted is the default */
int cm_QuestionOpen(void) { return cm_QuestionParty != -1; }

void cm_QuestionEnd(void) { cm_QuestionParty = -1; }

/* the run of the party p ends: a question of it still open here has its dialogs closed (the frames above its
   start popped), so that the player does not answer into nothing; the cutscene goes on with what counted */
static void cm_CloseQuestion(const G28REC *p) {
  if (p->id != cm_QuestionParty)
    return;
  if (sv_FrameDepth - cm_QuestionDepth > sv_PopRequest)
    sv_PopRequest = sv_FrameDepth - cm_QuestionDepth;
  cm_QuestionParty = -1;
  netsum_Trace("party %d: its question here closed at the deadline", p->id);
}

/* the questions of the open runs, asked once per run on this machine (the kind's ask), presentation as the
   cutscenes shown after an end: their draws leave the game's rand() alone */
static void cm_AskOpenParties(void) {
  unsigned int *rng;
  G28REC *p;
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    p = &cm_Parties_arr[i];
    if ((cm_AskedHere[i] == p->id && cm_AskedPhase[i] == cm_PartyRuns[i].phase) || !cm_RunStillOpen(p, p->id) ||
        cm_SharedKinds[p->kind].ask == 0)
      continue;
    cm_AskedHere[i] = p->id;
    cm_AskedPhase[i] = cm_PartyRuns[i].phase;
    netsum_Trace("party %d (kind %d) asks here, phase %d", p->id, p->kind, cm_AskedPhase[i]);
    rng = rng_ScopeBegin(rng_PresState());
    cm_Presenting = 1;
    cm_AskingNow = 1;
    cm_SharedKinds[p->kind].ask(p);
    cm_AskingNow = 0;
    cm_Presenting = 0;
    rng_ScopeEnd(rng);
  }
}
/* an input's arrival: taken while the run is open; after its end, or for a run that is not, it is dropped */
int cm_PartyAnswerArrived(const int *arg) {
  G28REC *p = cm_PartyById(arg[CMSYS_PARTY_ID]);
  CMPARTYRUN *r;
  int slot = arg[CMSYS_ANSWER_SLOT], done = arg[CMSYS_ANSWER_DONE] - 1;

  if (p == 0 || !cm_RunStillOpen(p, p->id) || slot >= CM_PARTY_ANSWERS || done >= CM_PARTY_ANSWERS ||
      (slot < 0 && done < 0))
    return 0;
  r = &cm_PartyRuns[p - cm_Parties_arr];
  if (arg[CMSYS_ANSWER_PHASE] != r->phase)
    return 0;
  if (slot >= 0) {
    r->answers[slot] =
        (r->answers[slot] & ~arg[CMSYS_ANSWER_MASK]) | (arg[CMSYS_ANSWER_VALUE] & arg[CMSYS_ANSWER_MASK]);
    netsum_Trace("party %d: answer %d is %08x", p->id, slot, r->answers[slot]);
  }
  if (done >= 0) {
    r->answered |= 1u << done;
    netsum_Trace("party %d: answer slot %d done, %x of %x", p->id, done, r->answered & r->asked, r->asked);
  }
  return 1;
}

static CMPARTYRUN *cm_RunOf(const G28REC *p) {
  CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];

  if (r->id != p->id)
    memset(r, 0, sizeof(*r));
  return r;
}

/* the humans a kind asks and their deadline, from the shared state as it is now */
static void cm_ArmRun(G28REC *p, CMPARTYRUN *r) {
  unsigned ticks = 0;

  r->asked = cm_SharedKinds[p->kind].asked != 0 ? cm_SharedKinds[p->kind].asked(p, &ticks) : 0;
  r->answered = 0;
  r->deadline = tb_GameTicks + ticks;
}

/* the run ends: the bookings in place, the cutscene owed where it is shown after the end or was not shown while
   the run was open, a question still open here closed */
static void cm_EndRun(G28REC *p, CMPARTYRUN *r) {
  int i, owed, idx = (int)(p - cm_Parties_arr);

  /* a fight is shown while it runs (cm_AskFight), one decided at once nowhere, as the original's remote end */
  owed = p->kind != CM_PARTY_FIGHT && cm_SharedOwed(p) &&
         (cm_SharedKinds[p->kind].shownAtEnd || cm_AskedHere[idx] != p->id);
  netsum_Trace("party %d (kind %d) resolves at tick %u%s, %x of %x done", p->id, p->kind, tb_GameTicks,
               owed ? ", shown here" : "", r->answered & r->asked, r->asked);
  cm_SharedKinds[p->kind].resolve(p);
  if (owed) {
    for (i = 0; i < CM_PARTY_RECORDS && cm_OwedParties[i].id != -1; i++)
      ;
    if (i < CM_PARTY_RECORDS)
      cm_OwedParties[i] = *p;
  }
  cm_CloseQuestion(p);
  memset(r, 0, sizeof(*r));
  cm_EndParty(p->id);
}

/* the party p's run in the minute step, in the events' region */
static void cm_StepPartyRun(G28REC *p) {
  CMPARTYRUN *r = cm_RunOf(p);
  int i;

  if (r->stage == CM_RUN_NONE) {
    if (p->used == 0 || (p->flags & 4) || gm_CompareTime(&ai_Time_rec, &p->time) <= 0)
      return;
    /* every fight's slot taken (cmfight.c CM_FIGHTS): it waits for one */
    if (p->kind == CM_PARTY_FIGHT && !cm_FightCanOpen())
      return;
    r->id = p->id;
    r->stage = CM_RUN_OPEN;
    r->rnd = p->seed;
    for (i = 0; i < CM_PARTY_ANSWERS; i++)
      r->answers[i] = CM_NO_ANSWER;
    if (cm_SharedKinds[p->kind].open != 0)
      cm_SharedKinds[p->kind].open(p);
    cm_ArmRun(p, r);
    netsum_Trace("party %d (kind %d) opens at tick %u, asks %x until tick %u", p->id, p->kind, tb_GameTicks,
                 r->asked, r->deadline);
    return;
  }
  if (cm_SharedKinds[p->kind].asked == 0)
    cm_EndRun(p, r);
}

/* a run of a kind that asks is due to end: every human asked is done or has left the game since, or its deadline
   has passed */
static int cm_RunDue(const G28REC *p) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];
  unsigned waits;
  int i;

  if (!cm_RunStillOpen(p, p->id) || cm_SharedKinds[p->kind].asked == 0)
    return 0;
  if (cm_SharedKinds[p->kind].busy != 0 && cm_SharedKinds[p->kind].busy(p))
    return 0;
  if ((int)(tb_GameTicks - r->deadline) >= 0)
    return 1;
  waits = r->asked & ~r->answered;
  for (i = 0; i < CM_PARTY_ANSWERS; i++)
    if ((waits >> i & 1) != 0 && cm_HumanPlaying(gm_FindChar(p->members[i])))
      return 0;
  return 1;
}

/* the due phase of the run r of the party p is settled (the kind's next): 1 when another follows, asked from now
   on, its answers taken from none; a question of the phase before still open here is closed */
static int cm_NextPhase(G28REC *p, CMPARTYRUN *r) {
  unsigned int seed = cut_GetRandSeed();
  int i, more;

  cut_RandSeed(r->rnd);
  more = cm_SharedKinds[p->kind].next(p, r);
  r->rnd = cut_GetRandSeed();
  cut_RandSeed(seed);
  if (!more)
    return 0;
  cm_CloseQuestion(p);
  for (i = 0; i < CM_PARTY_ANSWERS; i++)
    r->answers[i] = CM_NO_ANSWER;
  cm_ArmRun(p, r);
  netsum_Trace("party %d (kind %d) phase %d at tick %u, asks %x until tick %u", p->id, p->kind, r->phase,
               tb_GameTicks, r->asked, r->deadline);
  return 1;
}

void cm_PartyRunsTick(void) {
  int below = ai_NextPartyId, after = -1, i;
  AISHARED region;
  CMPARTYRUN *r;
  G28REC *p;

  for (i = 0; i < CM_PARTY_RECORDS && !cm_RunDue(&cm_Parties_arr[i]); i++)
    ;
  if (i == CM_PARTY_RECORDS)
    return;
  region = ai_SharedBegin(AI_PART_EVENTS);
  while ((p = cm_NextPartyById(after, below)) != 0) {
    after = p->id;
    if (!cm_RunDue(p))
      continue;
    r = &cm_PartyRuns[p - cm_Parties_arr];
    if (cm_SharedKinds[p->kind].next != 0 && cm_NextPhase(p, r))
      continue;
    cm_EndRun(p, r);
  }
  ai_SharedEnd(region);
}

int cm_FightAsking(int id, int phase) {
  G28REC *p = cm_PartyById(id);

  return p != 0 && p->kind == CM_PARTY_FIGHT && cm_RunStillOpen(p, id) &&
         cm_PartyRuns[p - cm_Parties_arr].phase == phase;
}

int cm_PartyRunsHold(void) {
  const G28REC *p;
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    p = &cm_Parties_arr[i];
    if (cm_RunStillOpen(p, p->id) && cm_SharedKinds[p->kind].asked != 0)
      return 1;
  }
  return 0;
}

/* the port's: the parties' decisions (cm_DecideParty) and shared runs (cm_StepPartyRun) in the minute step, in the
   events' region on every machine (cm.c cm_ExTime), by ascending id as the shared events run: their requests apply in
   place at once, where the original's owner sent them per frame and waited for each answer. A party made during the
   pass is decided from the next minute on. */
void cm_DecideParties(void) {
  int below = ai_NextPartyId, after = -1;
  AISHARED region;
  G28REC *p;

  region = ai_SharedBegin(AI_PART_EVENTS);
  while ((p = cm_NextPartyById(after, below)) != 0) {
    after = p->id;
    cm_DecideParty(p);
    if (p->id == after && cm_RunsShared(p))
      cm_StepPartyRun(p);
  }
  ai_SharedEnd(region);
}

int cm_PartyRunStage(const G28REC *p, CMRUNSTATE *s) {
  const CMPARTYRUN *r = &cm_PartyRuns[p - cm_Parties_arr];

  memset(s, 0, sizeof(*s));
  if (r->id != p->id || r->stage == CM_RUN_NONE)
    return CM_RUN_NONE;
  s->deadline = r->deadline;
  s->asked = r->asked;
  s->answered = r->answered;
  memcpy(s->answers, r->answers, sizeof(s->answers));
  s->phase = r->phase;
  s->rnd = r->rnd;
  memcpy(s->state, r->state, sizeof(s->state));
  return r->stage;
}

/* a run as the save holds it: id, stage, 4 words 0 (a minute deadline in the block's sixth version, which a load
   leaves), the answers; in t its tick deadline, the slots asked and those done; in s its phase, generator and
   state */
void cm_SavePartyRuns(int w[CM_PARTY_RECORDS][CM_PARTY_RUN_WORDS], unsigned t[CM_PARTY_RECORDS][CM_RUN_TICK_WORDS],
                      int s[CM_PARTY_RECORDS][CM_RUN_PHASE_WORDS]) {
  const CMPARTYRUN *r;
  int i;

  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    r = &cm_PartyRuns[i];
    memset(w[i], 0, sizeof(w[i]));
    w[i][0] = r->id;
    w[i][1] = r->stage;
    memcpy(&w[i][6], r->answers, sizeof(r->answers));
    t[i][0] = r->deadline;
    t[i][1] = r->asked;
    t[i][2] = r->answered;
    s[i][0] = r->phase;
    s[i][1] = (int)r->rnd;
    memcpy(&s[i][2], r->state, sizeof(r->state));
  }
}

/* after the party records (ls_ReadParties packs them from the first record on): each run goes to its party's. A run
   of a save without t gets its humans asked and its deadline from the loaded game, as if it opened now; one without
   s is in its first phase, its generator the party's seed (no kind that asks in phases ran shared before s) */
void cm_LoadPartyRuns(const int w[CM_PARTY_RECORDS][CM_PARTY_RUN_WORDS],
                      const unsigned t[CM_PARTY_RECORDS][CM_RUN_TICK_WORDS],
                      const int s[CM_PARTY_RECORDS][CM_RUN_PHASE_WORDS]) {
  CMPARTYRUN *r;
  G28REC *p;
  int i;

  memset(cm_PartyRuns, 0, sizeof(cm_PartyRuns));
  memset(cm_AskedHere, -1, sizeof(cm_AskedHere));
  memset(cm_AskedPhase, -1, sizeof(cm_AskedPhase));
  cm_FightResetAll();
  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    if (w[i][1] == CM_RUN_NONE || (p = cm_PartyById(w[i][0])) == 0)
      continue;
    r = &cm_PartyRuns[p - cm_Parties_arr];
    r->id = w[i][0];
    r->stage = w[i][1];
    memcpy(r->answers, &w[i][6], sizeof(r->answers));
    if (s != 0) {
      r->phase = s[i][0];
      r->rnd = (unsigned)s[i][1];
      memcpy(r->state, &s[i][2], sizeof(r->state));
    } else
      r->rnd = p->seed;
    if (t != 0) {
      r->deadline = t[i][0];
      r->asked = t[i][1];
      r->answered = t[i][2];
    } else
      cm_ArmRun(p, r);
    netsum_Trace("load: party %d's run asks %x (%x done) until tick %u%s", p->id, r->asked, r->answered, r->deadline,
                 t != 0 ? "" : ", from the load");
  }
}

/* 0x4e4cc0, the per-frame update of the 96 scene parties cm_Parties_arr (used, not flags 1 / 4), after their decisions
   (the port's cm_DecideParties): once its time has come the party is done when it has no check, when the player's
   character is a member of it running in its own party (flags 0x80) or owns it with flags 2; else it is dropped
   (cm_ClearParty). A done party within its hour runs (cm_ExecCutscene) and is dropped.
   The port's: a party is not dropped here but waits for its end (above, the shared lifetime). It stays per frame: it
   starts the cutscenes, which run frames */

int cm_UpdateParties(void) {
  G28REC *p;
  CMPARTYCHECK *chk;
  AITIME soon;
  int i, id;

  /* the port's: a cutscene runs on cm_RunRecord, which another one started from its frames would overwrite; a
     question's dialog stands for the cutscene the original asked it in */
  if (cm_CurrentFight != 0 || cm_AskingNow)
    return 0;
  cm_RunOwedParties();
  cm_AskOpenParties();
  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    p = &cm_Parties_arr[i];
    chk = &cm_PartyChecks[i];
    if (chk->stage != CM_CHECK_IDLE && chk->id != p->id)
      chk->stage = CM_CHECK_IDLE;
    if (chk->stage == CM_CHECK_DONE || chk->stage == CM_CHECK_ENDED) {
      /* the host may have left since: the end is the master's then */
      cm_PartyDoneHere(p, chk);
      continue;
    }
    if (p->used == 0 || (p->flags & 5) || cm_RunsShared(p))
      continue;
    soon = p->time;
    gm_AddTime(&soon, 0, -CM_PARTY_SOON_MINUTES, 0);
    if (cm_KindsArr[p->kind].check == 0 && gm_CompareTime(&ai_Time_rec, &p->time) > 0)
      p->done = 1;
    if (gm_CompareTime(&ai_Time_rec, &p->time) > 0 && p->done == 0) {
      if (cm_IsPartyMember(ai_Chars[ai_PlayerId].netId, p) != 0 &&
          (p->flags & 0x80)) {
        if (ai_Chars[ai_PlayerId].partyId == p->id)
          p->done = 1;
      } else if (p->host == ai_Chars[ai_PlayerId].netId && (p->flags & 2))
        p->done = 1;
      else {
        chk->id = p->id;
        chk->stage = CM_CHECK_DONE;
        cm_PartyDoneHere(p, chk);
        continue;
      }
    }
    if (gm_CompareTime(&ai_Time_rec, &soon) > 0 && p->done != 0) {
      id = p->id;
      chk->id = id;
      chk->stage = CM_CHECK_DONE;
      sv_QuickJump.panelFlag = 0;
      cm_RunParty(p);
      /* the record may have ended during the run, and another party taken it */
      if (p->id == id)
        cm_PartyDoneHere(p, chk);
    }
  }
  return 0;
}
/* the pending scene party with the smallest id (used, id not -1, flags 1), as the original's 0x4e4f40; the port's:
   without the parties this machine is done with and those that run shared */
static G28REC *cm_NextPendingParty(void) {
  G28REC *p, *best;
  CMPARTYCHECK *k;
  int i;

  best = 0;
  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    p = &cm_Parties_arr[i];
    k = &cm_PartyChecks[i];
    if (p->used == 0 || p->id == -1 || (p->flags & 1) == 0 || cm_RunsShared(p))
      continue;
    if (k->id == p->id && (k->stage == CM_CHECK_DONE || k->stage == CM_CHECK_ENDED))
      continue;
    if (best == 0 || (unsigned int)p->id < (unsigned int)best->id)
      best = p;
  }
  return best;
}
/* 0x4e4f80, runs all pending parties (cm_NextPendingParty) of the player pl that he is a member of: his
   partyId holds the id of the party while it runs (cm_ExecCutscene), every party is dropped (cm_ClearParty)
   and the field is sent back (cm_AddFieldValue / cm_SendFieldValues); 1 when one ran.
   The port's: the link is left alone. The original wrote it on this machine alone for the run and sent the old
   one back after it, which brought back the link to a party ended meanwhile; what read it for the run goes by the
   running cutscene (cm_PartyIsOurs) */

char ai_RunPendingParties(int pl) {
  G28REC *p;
  CMPARTYCHECK *chk;
  char ret;
  int id;

  ret = 0;
  /* the port's: done with here instead of dropped (the shared lifetime, above); their ends come later */
  while ((p = cm_NextPendingParty()) != 0) {
    id = p->id;
    chk = &cm_PartyChecks[p - cm_Parties_arr];
    chk->id = id;
    chk->stage = CM_CHECK_DONE;
    if (cm_IsPartyMember(ai_Chars[pl].netId, p) != 0) {
      cm_RunParty(p);
      ret = 1;
    }
    if (p->id == id)
      cm_PartyDoneHere(p, chk);
  }
  return ret;
}
/* 0x4e5050, the used party of the kind a with the thing b: its record, 0 without */

G28REC *cm_FindPartyOfKind(int a, int b) {
  int i;

  for (i = 0; i < 96; i++) {
    if (cm_Parties_arr[i].used != 0 && cm_Parties_arr[i].kind == a &&
        cm_Parties_arr[i].thing == b)
      return &cm_Parties_arr[i];
  }
  return 0;
}
/* 0x4e50a0, the used party with the id: its record, 0 without */

G28REC *cm_PartyById(int id) {
  int i;

  for (i = 0; i < 96; i++) {
    if (cm_Parties_arr[i].used != 0 && cm_Parties_arr[i].id == id)
      return &cm_Parties_arr[i];
  }
  return 0;
}
/* 0x4e50e0, the cutscene record cm_CutInfos whose playerId is id; 0 without */

CMCUTINFO *cm_CutInfoById(int id) {
  int i;

  for (i = 0; i < 16; i++) {
    if (cm_CutInfos[i].playerId == id)
      return &cm_CutInfos[i];
  }
  return 0;
}
/* 0x4e5120, the first free scene party record of cm_Parties_arr (id -1), 0 without; cm_AllocParty stores a
   new party there */

G28REC *cm_FreePartySlot(void) {
  int i;

  for (i = 0; i < 96; i++) {
    if (cm_Parties_arr[i].id == -1)
      return &cm_Parties_arr[i];
  }
  return 0;
}
/* 0x4e5150, stores a copy of the party src (0x114 bytes) in a free record, with the next id 0x61a658; the byte +0x31 defaults to 8; the record */

G28REC *cm_AllocParty(void *src) {
  G28REC *r;

  r = cm_FreePartySlot();
  if (r != 0) {
    memcpy(r, src, sizeof(G28REC));
    r->id = ai_NextPartyId;
    if (r->b31 == 0)
      r->b31 = 8;
  }
  return r;
}
/* the port's: the end of the party id, the body of the cancel's handler (cm.c cm_ExCancelParty): its members' and
   its host's links back to it (AICHAR.partyId) cleared, then the record */
int cm_EndParty(int id) {
  G28REC *q;
  AICHAR *c;
  int i;

  q = cm_PartyById(id);
  if (q == 0)
    return 0;
  for (i = 0; i < q->used; i++) {
    if (q->members[i] != -1) {
      c = gm_FindChar(q->members[i]);
      if (c != 0 && c->partyId == q->id)
        c->partyId = -1;
    }
  }
  if (q->host != -1 && (c = gm_FindChar(q->host)) != 0 && c->partyId == q->id)
    c->partyId = -1;
  cm_ClearParty(id);
  return 1;
}
/* 0x4e5180, clears the party record of the id (id -1 afterwards) */

void cm_ClearParty(int id) {
  G28REC *r;

  r = cm_PartyById(id);
  if (r != 0) {
    memset(r, 0, sizeof(G28REC));
    r->id = -1;
  }
}
/* 0x4e51b0, adds the character who to the party id (+0x30 count, +0x34 ids, at most 16) unless he is in it: 1 when added */

int cm_AddPartyMember(int id, int who) {
  G28REC *r;
  int i, n;

  r = cm_PartyById(id);
  if (r != 0) {
    i = 0;
    n = r->used;
    for (; i < n; i++) {
      if (r->members[i] == who)
        return 0;
    }
    if (r->used < 0x10) {
      r->members[n] = who;
      r->used++;
      /* the port's: the running copy (cm_RunParty) sees the change as the original's record did */
      if ((r = cm_RunningCopy(id)) != 0 && r->used < 0x10)
        r->members[r->used++] = who;
      return 1;
    }
  }
  return 0;
}
/* 0x4e5210, removes the character who from the party id (his id becomes -1) and, when it is the running party 0x6f0d90, from its member slots (0x92caf0); 0
   when there is no such party */

int cm_RemovePartyMember(int id, int who) {
  G28REC *r;
  int i;

  r = cm_PartyById(id);
  if (r == 0)
    return 0;
  for (i = 0; i < r->used; i++) {
    if (r->members[i] == who) {
      r->members[i] = -1;
      break;
    }
  }
  /* the port's: the running copy (cm_RunParty) sees the change as the original's record did */
  if ((r = cm_RunningCopy(id)) != 0) {
    for (i = 0; i < r->used; i++) {
      if (r->members[i] == who) {
        r->members[i] = -1;
        break;
      }
    }
  }
  if (cm_FightSelectParty(id)) {
    for (i = 0; i < 16; i++) {
      if (cm_FightCuts[i].playerId == who) {
        cm_FightCuts[i].playerId = -1;
        break;
      }
    }
    cm_FightSelectRest();
  }
  return 1;
}
/* 0x4e52a0, sets the seed (logged "cut_randseed: %i") */

void cut_RandSeed(unsigned int seed) {
  char buf[0x40];

  cut_RandomState = seed;
  sprintf(buf, "cut_randseed: %i", seed);
}
/* 0x4e52c0, the seed (logged "cut_getrandseed: %i") */

unsigned int cut_GetRandSeed(void) {
  char buf[0x40];

  sprintf(buf, "cut_getrandseed: %i", cut_RandomState);
  return cut_RandomState;
}
/* 0x4e52f0, a random number below n (logged "cut_rnd: %i"), 0 for n == 0 */

unsigned int cm_Random(unsigned int n) {
  char buf[0x40];

  if (n == 0)
    return 0;
  cut_RandomState = cut_RandomState * 0x41c64e6d + 0x3039;
  sprintf(buf, "cut_rnd: %i", (cut_RandomState >> 16) % 0x7fffu);
  return ((cut_RandomState >> 16) % 0x7fffu) % n;
}
/* 0x4e5360, a random float in [0, 1) (logged "cut_rndfloat: %f") */

double cm_RandomFloat(void) {
  char buf[0x40];

  cut_RandomState = cut_RandomState * 0x41c64e6d + 0x3039;
  sprintf(buf, "cut_rndfloat: %f",
          (float)((cut_RandomState >> 16) % 0x7fffu) * 3.0518509e-5f);
  return (float)((cut_RandomState >> 16) % 0x7fffu) * 3.0518509e-5f;
}
/* 0x4e53e0, the progress of the dialog dlg: with c set the clock 0x6333cc and the duration a are stored (and the window cleared, 0x475e40);
   else the left percent of the duration is the value; the slider (0x475cb0, 0 .. 100) is set to it, returned */

int cm_DialogTimer(int dlg, int a, int c) {
  int v;

  v = 100;
  if (c != 0) {
    cm_DialogStart = d3_Time;
    cm_DialogLength = a;
    d2_SetObjEnabled(dlg, 0);
  } else {
    v = (int)((1.0f - (float)(unsigned int)(d3_Time - cm_DialogStart) /
                          cm_DialogLength) *
              100.0f);
    v = v > 0 ? v : 0;
  }
  d2_SetObjValue(dlg, 0, 100, v);
  return v;
}
/* 0x4e5470, a message box for the text id with the flags (2: "Messagebox_Autosize", 0x10: "_BIG", 0x20: "_VERY_BIG", 0x100: "_NONE_PERGA" (form 1), else "misc\\Messagebox";
   8: the frame wait flags 0x717c6, 0x80: a timer slider (0x500 ms), 0x40: raises the dialog's windows every frame, 4: ends after 500 ms): the dialog's
   objects are put into a radio group (all but the type 0x40), the loop runs the frame wait sv_RunFrame until the stop request; the answer: the selected
   button index + 1 when the text window is clicked, 0 otherwise (a right click on it, the escape key, a timeout); not reentrant (cm_MessageBoxOpen). */

int cm_MessageBox(intptr_t id, int flags) {
  unsigned long t0;
  int ret, win, textwin, radio, i, k, slider, fl;

  t0 = d3_Time;
  slider = -1;
  ret = 0;
  if (cm_MessageBoxOpen != 0)
    return 0;
  fl = sv_FrameMask & ~0x38;
  if (flags & 2)
    win = d2_OpenForm(0, 0, "misc\\Messagebox_Autosize");
  else if (flags & 0x10)
    win = d2_OpenForm(0, 0, "misc\\Messagebox_BIG");
  else if (flags & 0x20)
    win = d2_OpenForm(0, 0, "misc\\Messagebox_VERY_BIG");
  else if (flags & 0x100) {
    win = d2_OpenForm(0, 0, "misc\\Messagebox_NONE_PERGA");
    d2_SetForm(win, 1);
  } else
    win = d2_OpenForm(0, 0, "misc\\Messagebox");
  if (flags & 8)
    fl = 0x717c6;
  io_PrintText(id);
  textwin = d2_LastWindow;
  d2_CentreViewWindows(win);
  cm_MessageBoxOpen = 1;
  radio = d2_CreateRadioGroup(0);
  for (i = 0; i < d2_LastWindowPtr->nobjs; i++) {
    k = d2_LastWindowPtr->objs[i];
    if (d2_Objs_ptr[k].type != 0x40)
      d2_RadioAdd(radio, k);
  }
  d2_RadioSelect(radio, 0);
  d2_SetForm(win, 0);
  if (flags & 0x80)
    slider = d2_WinOpenSlider(0x1c, d2_LastWindowPtr->h - 0x18,
                              d2_LastWindowPtr->w - 0x40, 0, 0x1f4, 0x83, 0x42,
                              d2_LastWindow);
  while (sv_RunFrame(cm_MessageBox, fl) != 0) {
    d2_MenuNavigate(radio);
    if (flags & 0x40)
      d2_RaiseViewWindows(win);
    if (d2_ClickId == D2CLICK_TEXT && d2_HitWindow == textwin) {
      ret = d2_arRadios[radio].sel + 1;
      sv_PopRequest = 1;
    } else if (d2_ClickId == 1 && d2_HitWindow == textwin || dii_Last == DIK_ESCAPE) {
      ret = 0;
      sv_PopRequest = 1;
    }
    if (dm_L.rup != 0)
      sv_PopRequest = 1;
    if ((flags & 0x80) && slider != -1)
      d2_SetObjValue(slider, 0, 0x1f4, d3_Time - t0);
    if ((flags & 4) && d3_Time > t0 + 0x1f4)
      sv_PopRequest = 1;
  }
  cm_MessageBoxOpen = 0;
  d2_RadioClear(radio);
  d2_CloseView(win);
  return ret;
}
/* the picture show's member callback: it asks nobody (the original's 0x44ee40, an empty function of the engine) */
static void cm_AskNobody(CMCUTINFO *r, void *ctx) {}
/* 0x4e5730, registers the scene kind: the run function (+0), the callbacks of the members of the kind 6 (+4) and of the others (+8), the check (+0x10) and
   the flag +0xc (1: cm_RunSceneParty asks the members all at once, 0: one after the other) */

void cm_RegisterSceneKind(int kind, void (*run)(G28REC *), CMASK cb4, CMASK cb8, int (*check)(G28REC *),
                          char flag) {
  cm_KindsArr[kind].run = run;
  cm_KindsArr[kind].askPlayer = cb4;
  cm_KindsArr[kind].askOther = cb8;
  cm_KindsArr[kind].check = check;
  cm_KindsArr[kind].allAtOnce = flag;
}
/* 0x4e5770, the init of the scene code: the party records are cleared (id -1) and the scene kinds are registered: 0 the picture show (0x4e0010), 1 the council
   votes (0x4d8e20), 2 the trial (0x4db700), 3 the fight (0x4d63e0), 4 the duel, 5 the execution, 6 the wedding, 7 the birth, 8 the death, 9 the bankruptcy, 10
   the auction (0x4e1a80), 11 the sale (0x4e2860) */

void cm_InitScenes(void) {
  int i;

  memset(cm_Parties_arr, 0, sizeof(cm_Parties_arr));
  memset(cm_PartyChecks, 0, sizeof(cm_PartyChecks));
  memset(cm_PartyRuns, 0, sizeof(cm_PartyRuns));
  cm_FightResetAll();
  memset(cm_AskedHere, -1, sizeof(cm_AskedHere));
  memset(cm_AskedPhase, -1, sizeof(cm_AskedPhase));
  for (i = 0; i < CM_PARTY_RECORDS; i++) {
    cm_Parties_arr[i].id = -1;
    cm_OwedParties[i].id = -1;
  }
  cm_RegisterSceneKind(0, cm_RunPictureShow, cm_AskNobody, 0, 0, 0);
  cm_RegisterSceneKind(1, cm_RunCouncilSession, cm_SessionAskPlayer,
                       cm_SessionAskAI, 0, 0);
  cm_RegisterSceneKind(2, cm_RunTrial, cm_TrialAskPlayer, cm_TrialAskAI,
                       cm_CheckTrial, 0);
  cm_RegisterSceneKind(3, cm_RunFight, cm_AskNobody, 0, cm_CheckFight, 1);
  cm_RegisterSceneKind(4, cm_RunDuel, cm_DuelAskPlayer, cm_DuelAskAI,
                       cm_DuelAftermath, 0);
  cm_RegisterSceneKind(5, cm_RunExecution, 0, 0, cm_ExecutionAftermath, 0);
  cm_RegisterSceneKind(6, cm_RunWedding, 0, 0, cm_CheckWedding, 0);
  cm_RegisterSceneKind(7, cm_RunBirth, 0, 0, cm_CheckBirth, 0);
  cm_RegisterSceneKind(8, cm_RunDeath, 0, 0, cm_DeathSceneCheck, 0);
  cm_RegisterSceneKind(9, cm_RunBankruptcy, 0, 0, 0, 0);
  cm_RegisterSceneKind(10, cm_RunAuction, cm_AuctionAskPlayer, cm_AuctionAskAI,
                       cm_CheckAuction, 1);
  cm_RegisterSceneKind(11, cm_RunSale, 0, 0, 0, 0);
  cm_ResetCutInfos(0);
}
