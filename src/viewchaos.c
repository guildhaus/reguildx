/* viewchaos.c -- The port's VIEWCHAOS=<seed>, a test's (include/viewchaos.h). Each change is traced
   ("viewchaos: <kind> ..."), for netsim's counts (tools/netsim.zig reportViewChaos). */
#include <dinput.h>
#include "ai.h"
#include "cm.h"
#include "d3.h"
#include "f3gm.h"
#include "lc.h" /* ai_stBldCartList, the panels */
#include "menu.h"
#include "netsum.h"
#include "sv.h"
#include "testplay.h"
#include "viewchaos.h"

unsigned gm_PermissionBits(unsigned p, struct AIBLD *b, struct AIOBJ *o, const struct AICHAR *c); /* 0x503530 */

int viewchaos_ScrollKey;
int viewchaos_Acting = -1;

static int vc_On;
static unsigned int vc_Seed;
static unsigned int vc_Frames, vc_Next, vc_KeyUntil;
static AIBLD *vc_Visit, *vc_Left;
static unsigned int vc_VisitUntil;
static int vc_VisitEntered;
static int vc_WindowDepth;
static unsigned int vc_WindowFrames, vc_WindowUntil;

/* the frames between two changes, and those a scroll or a shown building lasts: at about 55 frames a game minute
   (an unpaced netsim's frame takes one tick), a change every 1 to 4 game minutes */
enum { VC_GAP_MIN = 40, VC_GAP_SPREAD = 160, VC_KEY_MIN = 10, VC_KEY_SPREAD = 80, VC_VISIT_MIN = 120,
       VC_VISIT_SPREAD = 480, VC_WINDOW_MIN = 20, VC_WINDOW_SPREAD = 200 };

void viewchaos_Configure(unsigned int seed) {
  vc_On = 1;
  vc_Seed = seed;
}

int viewchaos_ShowsBuilding(void) { return vc_Visit != 0; }

/* below n, n > 0 */
static unsigned int vc_Random(unsigned int n) {
  vc_Seed = vc_Seed * 0x41c64e6du + 0x3039u;
  return (vc_Seed >> 16) % n;
}

/* a building of any owner that the camera can be put at, 0 none */
static AIBLD *vc_AnyBuilding(int room) {
  int i, k, n = 0;
  AIBLD *b;

  for (k = 0; k < 2; k++) {
    int pick = k ? (int)vc_Random((unsigned)n) : -1;

    for (i = 0; i < AI_MAX_BUILDINGS; i++) {
      b = &ai_Buildings[i];
      if (b->type == gb_NULL || AI_BLD_VIEW(b)->object == 0 || (room && sv_BuildingRoom(b) == 0))
        continue;
      if (k == 0)
        n++;
      else if (pick-- == 0)
        return b;
    }
    if (n == 0)
      return 0;
  }
  return 0;
}

/* a character of the player's that a click selects (sv.c sv_HandleObjects), 0 none */
static AICHAR *vc_OwnCharacter(void) {
  int i, k, n = 0;
  AICHAR *c;

  for (k = 0; k < 2; k++) {
    int pick = k ? (int)vc_Random((unsigned)n) : -1;

    for (i = 0; i < AI_MAX_CHARS; i++) {
      c = &ai_Chars[i];
      if (c->id == 0xffff || c->lifeState <= 0 || AI_SCENE(c) == 0 ||
          (gm_PermissionBits(ai_PlayerId, 0, 0, c) & 0x800) == 0 ||
          (c->staffKind == 0x1c && (c->workSet.flags & 1) != 0))
        continue;
      if (k == 0)
        n++;
      else if (pick-- == 0)
        return c;
    }
    if (n == 0)
      return 0;
  }
  return 0;
}

/* a cart of a building of the player's, 0 none */
static AIOBJ *vc_OwnCart(void) {
  AIOBJ *carts[sizeof(ai_stBldCartList.carts) / sizeof(ai_stBldCartList.carts[0])];
  AIBLD *b;
  int i, n;

  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    b = &ai_Buildings[(i + vc_Random(AI_MAX_BUILDINGS)) % AI_MAX_BUILDINGS];
    if (b->type != gb_NULL && b->owner == ai_PlayerId && (n = gm_BuildingCarts(b, carts)) > 0)
      return carts[vc_Random((unsigned)n)];
  }
  return 0;
}

static void vc_Camera(void) {
  static const int keys[] = {DIK_LEFT, DIK_RIGHT, DIK_UP, DIK_DOWN};
  D3VECTOR rot;
  AIBLD *b;

  switch (vc_Random(5)) {
  case 0:
    viewchaos_ScrollKey = keys[vc_Random(4)];
    vc_KeyUntil = vc_Frames + VC_KEY_MIN + vc_Random(VC_KEY_SPREAD);
    netsum_Trace("viewchaos: scroll %d for %u frames", viewchaos_ScrollKey, vc_KeyUntil - vc_Frames);
    return;
  case 1:
    sv_PlaceCamera((float)vc_Random(101) / 100.0f);
    netsum_Trace("viewchaos: zoom");
    return;
  case 2:
    rot.x = d3_pCamera->rotation.x;
    rot.y = d3_pCamera->rotation.y + (float)vc_Random(360) * 0.0174533f;
    rot.z = d3_pCamera->rotation.z;
    d3_SetObjectRot(d3_pCamera, &rot);
    sv_ViewRotEntries.x = rot.x;
    sv_ViewRotEntries.y = rot.y;
    sv_ViewRotEntries.z = rot.z;
    netsum_Trace("viewchaos: turn");
    return;
  default:
    if ((b = vc_AnyBuilding(0)) == 0)
      return;
    if (vc_Random(2))
      sv_CameraToObject(b);
    else
      sv_FlyCameraToObject(b);
    netsum_Trace("viewchaos: camera to building %d", b->id);
  }
}

static void vc_Panel(void) {
  AIBLD *b;
  AICHAR *c;
  AIOBJ *cart;

  sv_ClearSelection();
  sv_PickedObject = 0;
  sv_SelectedItemObj = 0;
  switch (vc_Random(4)) {
  case 0:
    if ((b = vc_AnyBuilding(0)) == 0)
      return;
    sv_PickedObject = b;
    sv_SelectedModel = AI_BLD_VIEW(b)->object;
    netsum_Trace("viewchaos: panel of building %d", b->id);
    return;
  case 1:
    if ((c = vc_OwnCharacter()) == 0)
      return;
    AI_SELECTED(&ai_Chars[c->id]) = 1;
    sv_SelectedChrPtr = c;
    sv_PanelCartChar = (int)AI_SCENE(&ai_Chars[c->id]);
    ai_SelectedCount = 1;
    netsum_Trace("viewchaos: panel of character %d", c->id);
    return;
  case 2:
    if ((cart = vc_OwnCart()) == 0)
      return;
    sv_SelectedItemObj = cart;
    netsum_Trace("viewchaos: panel of cart %d", cart->objId);
    return;
  default:
    netsum_Trace("viewchaos: panel cleared");
  }
}

/* a building of the player's, 0 none */
static AIBLD *vc_OwnBuilding(void) {
  AIBLD *b;
  int i;

  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    b = &ai_Buildings[(i + vc_Random(AI_MAX_BUILDINGS)) % AI_MAX_BUILDINGS];
    if (b->type != gb_NULL && b->owner == ai_PlayerId)
      return b;
  }
  return 0;
}

/* a read-only window of the panel's, as its button opens it, until a right click's pop closes it
   (viewchaos_ClosesWindow). Each sends nothing on its opening and closing, and changes nothing shared but by a
   click into it (lcamt.c, lcdom.c, f3gm.c): the statistics, the ranking, the family tree, the player's books, a
   building's balance, the income history */
static void vc_Window(void) {
  static const char *const names[] = {"city statistics", "players compared", "family tree", "player statistics",
                                      "building balance", "income history"};
  int k = (int)vc_Random(6);
  AIBLD *b = k == 4 ? vc_OwnBuilding() : 0;

  if (k == 4 && b == 0)
    return;
  vc_WindowDepth = sv_FrameDepth + 1;
  vc_WindowFrames = 0;
  vc_WindowUntil = VC_WINDOW_MIN + vc_Random(VC_WINDOW_SPREAD);
  netsum_Trace("viewchaos: window %s", names[k]);
  switch (k) {
  case 0:
    ai_CityStatsPanel();
    break;
  case 1:
    ai_PlayerComparePanel();
    break;
  case 2:
    ai_FamilyTreeWindow(ai_Chars[ai_PlayerId].netId, 0x11, 0, 0x657c7);
    break;
  case 3:
    ai_PlayerStatsPanel();
    break;
  case 4:
    ai_BuildingDetailWindow(b);
    break;
  default:
    gm_StatisticsScreen();
  }
  vc_WindowDepth = 0;
}

int viewchaos_ClosesWindow(int depth) {
  if (vc_WindowDepth == 0 || depth != vc_WindowDepth)
    return 0;
  return ++vc_WindowFrames >= vc_WindowUntil || tp_WantsScreen();
}

/* the graphics and sound options as the options' screens apply them, not written to the options file */
static void vc_Options(void) {
  ai_GfxDetail = (unsigned char)vc_Random(3);
  ai_GfxShadowDetail = (unsigned char)vc_Random(3);
  ai_GfxFloorLod = (unsigned char)vc_Random(3);
  ai_GfxCharDetail = (unsigned char)vc_Random(2);
  ai_GfxLodHandling = (unsigned char)vc_Random(2);
  ai_ApplyGfxOptions();
  ai_SoundOptions.masterVolume = vc_Random(0x80);
  ai_SoundOptions.sfxVolume = vc_Random(0x80);
  ai_SoundOptions.msxVolume = vc_Random(0x80);
  ai_ApplyVolumes();
  netsum_Trace("viewchaos: options details %d shadows %d floor %d bodies %d lod %d", ai_GfxDetail,
               ai_GfxShadowDetail, ai_GfxFloorLod, ai_GfxCharDetail, ai_GfxLodHandling);
}

static void vc_StartVisit(void) {
  AIBLD *b = vc_AnyBuilding(1);

  if (b == 0 || !sv_VisitBuilding(b))
    return;
  vc_Visit = b;
  vc_VisitEntered = 0;
  vc_VisitUntil = vc_Frames + VC_VISIT_MIN + vc_Random(VC_VISIT_SPREAD);
  netsum_Trace("viewchaos: visit building %d", b->id);
}

/* the shown building left at its time, or at once for the test player's step; one that is not shown by its time
   given up (the click's quick jump takes frames, and may not take it) */
static void vc_VisitFrame(void) {
  int over = vc_Frames >= vc_VisitUntil || tp_WantsScreen();

  if (sv_VisitedBuilding() == vc_Visit) {
    vc_VisitEntered = 1;
    if (over)
      sv_LeaveBuilding();
    return;
  }
  if (!vc_VisitEntered && !over)
    return;
  netsum_Trace("viewchaos: left building %d%s", vc_Visit->id, vc_VisitEntered ? "" : ", never shown");
  vc_Left = vc_Visit;
  vc_Visit = 0;
}

void viewchaos_Frame(void) {
  int k;

  /* a frame run inside another's (a dialog's, a question's, a shown fight's) is not the screen's: a building left
     there would be gone under the frame that runs the building */
  if (!vc_On || ai_PlayerId == AI_NO_CHAR || d3_pCamera == 0 || sv_FrameNest != 1)
    return;
  vc_Frames++;
  if (vc_Frames >= vc_KeyUntil)
    viewchaos_ScrollKey = 0;
  viewchaos_Acting = sv_FrameNest;
  if (vc_Visit != 0)
    vc_VisitFrame();
  else if (vc_Left != 0 && sv_VisitedBuilding() == vc_Left && !tp_WantsScreen())
    sv_LeaveBuilding(); /* given up, and shown after all */
  else if (tp_WantsScreen() || d3_CurrentScene != 0 || sv_VisitedBuilding() != 0)
    viewchaos_ScrollKey = 0;
  else if (vc_Frames >= vc_Next) {
    vc_Next = vc_Frames + VC_GAP_MIN + vc_Random(VC_GAP_SPREAD);
    k = (int)vc_Random(10);
    if (k < 4)
      vc_Camera();
    else if (k < 7)
      vc_Panel();
    else if (k == 7)
      vc_StartVisit();
    else if (k == 8)
      vc_Window();
    else
      vc_Options();
  }
  viewchaos_Acting = -1;
}
