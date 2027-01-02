/* lc.h -- the production / trade windows (unnamed): the table init and the "Handel\Handel_PRODUKTION"
   screen, see src/game/unk_58bbd0.c */
#ifndef LC_H
#define LC_H
struct VFSFILE;

#include "am_types.h" /* G9DOMIZIL, the Domizil table's entry (ai_DomizilTable) */
#include "ai_types.h" /* AITIME, the goods-reserve clock (LCSETTINGS.reserveTime) */
#include "ai_bld.h"   /* AIPRODSETTING, the production settings */
#include "portable.h" /* intptr_t: a text id or a string in one parameter */

struct AIBLD;
struct AIOBJ;
struct AMTOFFICE;
struct D2SURF;
struct AIOBJ;
struct D3SCENE;
struct D3OBJECT;
struct D3VECTOR;

/* 0x62aae8: the 15 building groups, 0x50 bytes each: the name, then its 12 kind ids (ai_BuildingName) */
typedef struct AIBUILDNAME {
  char name[0x20];
  int ids[0xc];
} AIBUILDNAME;
extern AIBUILDNAME ai_BuildNames[0xf]; /* 0x62aae8 */
extern int
    ai_BuildGroup; /* 0x62af98, the building group the construction window shows (1 .. 9) */
/* 0x62afa0: the opening hours of a building class (AIBLDPROTO.buildingClass), 8 bytes a row, ended by class 0 */
typedef struct LCOPENHOURS {
  int buildingClass;  /* 0x0, the class the row is for */
  unsigned char open; /* 0x4, the hour it opens */
  unsigned char
      close; /* 0x5, the hour it closes (open while open <= hour < close) */
} LCOPENHOURS;
extern LCOPENHOURS
    ai_OpeningHours[19]; /* 0x62afa0, ai_IsBuildingOpen's table */
extern float
    ai_MapCellScale; /* 0x62c270, the town map pixels per scene cell (7.5 / 5.33) */

void ai_InitProductionTables(
    void); /* 0x58bbd0, the production window's table init */
int ai_ProductionWindow(
    struct AIBLD *
        bld); /* 0x58bd60, the production window "Handel\Handel_PRODUKTION" of the building */
void ai_MarketContact(
    struct AIBLD *b); /* 0x58f510, the shop-counter contact of a building */
void ai_RunObjectRoom(
    struct AIOBJ *
        room); /* 0x59f410, runs the room object of the building the player is in (its kind's handler) */
int ai_BuildingName(int id,
                    char *out); /* 0x58f640, the building name of a kind id */

/* the "vg_" object list ai_VgFilter collects (ai_ShowVgObjects, cm's building creation) */
typedef struct AIVGLIST {
  struct D3OBJECT *objs[0x20]; /* 0x00 */
  int count;                   /* 0x80 */
} AIVGLIST;
/* the construction-site record lc_GetGebaeudeBauplatz fills (0x54 bytes: cm's building creation clears 0x15 dwords) */
typedef struct AIBUILDSITE {
  union {
    char name
        [0x40]; /* 0x00, the building name (ai_BuildingName), then the "bk_" site object's name */
    int nameHead; /* 0x00, cleared before the name is written */
  };
  D3VECTOR4 pos; /* 0x40, the owner's world position (d3_PointToWorld) */
  struct D3OBJECT
      *object; /* 0x50, the "bk_" site object ai_FindBauplatz found */
} AIBUILDSITE;
char ai_VgFilter(
    struct D3OBJECT *obj,
    void
        *ctx); /* 0x58f920, d3_ForEachObject callback: collects "vg_" objects */
int lc_GetGebaeudeBauplatz(
    AIBUILDSITE *out,
    struct AIBLD *b); /* 0x58fc40, the construction site of a building */
void ai_CheckBuildSites(void); /* 0x58fb60 */
/* 0x61168c: the "%1G" format of the map's city names (ai_FormatCityName). */
void ai_TradeContactChecks(
    void); /* 0x5912c0, the pending trade / master checks every contact listener runs once per frame */
/* The windows the building contacts open (defined far below their callers in the .c). */
int ai_TransportWindow(
    struct AIBLD *bld,
    unsigned int
        mode); /* 0x5af1d0, the transport window of a building (sv_UpdatePanel: mode 1) */
void ai_StorageWindow(struct AIBLD *bld,
                      struct AIOBJ *list); /* 0x5b26b0, the store window */
int ai_ProductionGoodsWindow(
    struct AIBLD *
        bld); /* 0x593150, the goods / production window a kontor contact opens */
void ai_SpyReportsWindow(
    struct AIBLD *
        bld); /* 0x5a45c0, the spy reports window "locations\diebesgilde\diebesgilde_informationen" of a guild building */
void ai_GelageWindow(
    struct AIBLD *
        bld); /* 0x5b9f30, the "special\gelage" window of the kontor contacts */
void ai_TrainingWindow(
    struct AIBLD *
        bld); /* 0x5bba00, the "special\training" window (regeneration / target / straw-dummy plates) */
void ai_EquipWindow(
    struct AIBLD *
        bld); /* 0x5bb350, the equip window of the AUSRUESTEN / weapon-stand plates */
void ai_BuildingWindow(
    struct AIBLD *
        bld); /* 0x5b84f0, the options window of a building (sell, renovate, upgrade, ...) */
int ai_BeatingCallback(
    const struct AICHAR *ch,
    int n); /* 0x5b3f30, the beating window (lcdom.c), the amount menu's pick callback */
void ai_ManagedBuildingWindow(
    struct AIBLD *
        bld); /* 0x5b8fc0, its variant for the classes 3 / 5 with the permission 0x10 */
struct AMOUNTCFG;
struct AICHAR;
void ai_AmountInfoWindow(
    int kind,
    const struct AICHAR
        *ch); /* 0x5c1a80, the info box of an amount kind (ch is not read) */
void ai_AmountKindMenu(
    void (*pick)(int kind), char *caption,
    int withKind8); /* 0x5c1b40, the seven-button amount kind menu: pick gets the clicked kind */
void ai_AgendaOfficeList(
    int kind); /* 0x5c1e10, the agenda of one office column (ai_AmountKindMenu's callback) */
void ai_OpenLawBook(
    int book); /* 0x5c2160, the law book 0x111 / 0x112 / 0x113 */
void ai_LawBookInfoWindow(int textId,
                          int lawText); /* 0x5c2410, the info box of one law */
const struct AICHAR *ai_AmountMenu(
    struct AMOUNTCFG *cfg, char *caption, char *prompt,
    int (*pick)(
        const struct AICHAR *,
        int)); /* 0x5c1130, the special-amount menu: returns the chosen character record (0: none) */
void ai_PersonnelBook(
    struct AIBLD *bld,
    char *
        model); /* 0x5aab80, the personnel book of a building (ob_PERSONALBUCH) */
void ai_MercenaryBook(
    struct AIBLD *bld,
    char *
        model); /* 0x5ac110, the mercenary book of a building (ob_SOELDNERBUCH) */
void ai_HelperBook(
    struct AIBLD *bld,
    char *
        model); /* 0x5ad150, the helpers' book of a building (ob_GEHILFENBUCH) */
void ai_MasterLetterWindow(
    struct AIBLD
        *bld); /* 0x5c3200, opens the master letter of the player's building */
int ai_FreeProdSetting(
    int id); /* 0x5a86c0, unlinks and frees the production setting of the building id (ai_ProdSetting), -1 when it has none */

/* the placement-candidate list of the build screen (ai_BauplatzFilter / ai_FindBauplaetze) */
extern struct D3OBJECT **ai_BauplatzLstPtr; /* 0x6f5308 */

/* the goods grids of the production window (ai_InitProductionTables sets them up, ai_UpdateProdGoodsList fills
   them from the store, ai_LayoutProdGoodsList lays them out): a row of four slots, and a slot */
typedef struct LCPRODROW { /* 0x14 bytes */
  int x; /* 0x00, the row's place in the window: centred by its open slots' picture */
  int y; /* 0x04, (the picture 0x743's height + 0x16) * row (the second grid + 0xb6) */
  int shown; /* 0x08, the slots the title picture shows (-1 at the init) */
  int slots; /* 0x0c, the slots of the row the building's level opens (0 .. 4) */
  int title; /* 0x10, the row's title picture 0x743, -1 = not made yet */
} LCPRODROW;
typedef struct LCPRODSLOT { /* 0x38 bytes */
  int good;  /* 0x00, the goods in the slot (an ai_ObjProtos index), 0 = empty */
  int obj04; /* 0x04, -1 at the init (no reader read yet) */
  int x;     /* 0x08, its place in the grid: (i % 4) * 0x40 + 0x10 */
  int y;     /* 0x0c, (i / 4) * 0x40 + 0x10 (the second grid + 0xd0) */
  int check; /* 0x10, the goods' icon: an input icon with the amount to take (type 0x41) where the
                slots take input, else a picture; -1 = none */
  int label; /* 0x14, the side's label picture (0x747 buy / 0x746 sell), -1 = none */
  int priceText;    /* 0x18, the sell price text, -1 = none */
  int buyPriceText; /* 0x1c, the buy price text, -1 = none */
  int slider; /* 0x20, the stock bar (amount / reserved of the stock); a click on it cycles the
                 goods' reserve (AIOBJ.reserve 0 .. 4), -1 = none */
  int win; /* 0x24, a child window (its parent object moves with the slot), -1 = none */
  int obj28; /* 0x28, -1 at the init (no reader read yet) */
  int reserved; /* 0x2c, the stock kept from buyers: the store's stock * AIOBJ.reserve / 4 */
  int amount; /* 0x30, the amount in the store (gm_ListAmount) */
  int stock;  /* 0x34, the store's stock of the goods (gm_ListStock) */
} LCPRODSLOT;
extern LCPRODROW ai_ProductionRows[4]; /* 0x6f4f00, the rows of the first grid */
extern LCPRODSLOT ai_ProdGoods
    [16]; /* 0x6f4f60, the first grid: the goods of the types 0x17 / 0x25 */
extern LCPRODROW ai_ProdRows2[2]; /* 0x6f52e0, the rows of the second grid */
extern LCPRODSLOT
    ai_ProdGoods2[8]; /* 0x6f58a0, the second grid: the other goods */
extern LCPRODSLOT ai_ProductionColumnSlots
    [16]; /* 0x6f5a80, a slot per production column (ai_InitProductionTables lays them out) */

/* the goods columns of the production window "Handel\Handel_PRODUKTION" (ai_ProductionWindow; ai_InitProductionTables sets
   them up, ai_UpdateResourceColumns builds their windows) */
typedef struct LCPRODCOL { /* 0x58 bytes */
  int good;     /* 0x00, the goods the column makes (an ai_ObjProtos index) */
  int in[4];    /* 0x04, its input goods (AIOBJPROTO.in), 0 = none */
  int need[4];  /* 0x14, the amount of each input one run takes (AIOBJPROTO.need) */
  int x;        /* 0x24, the column window's x (0x10) */
  int y;        /* 0x28, its y (8 + column * 0x78) */
  int selected; /* 0x2c, the selected entry of the column, -1 = none (ai_UpdateProdColumns sets it from
                   0x6f5a60 and compares it; reasoned guess from those uses) */
  int win;      /* 0x30, the column's child window, -1 = not built yet */
  int pic; /* 0x34, the goods picture: a click on it (d2_PointerObj) picks the column */
  int bar; /* 0x38, the progress picture 0x4fd of the running job, -1 = none */
  int inPics[4]; /* 0x3c, the pictures of the four inputs */
  int amountWin; /* 0x4c, the child window of the amount text */
  int maxAmount; /* 0x50, what the inputs in store make: the fewest runs over the inputs
                    times AIOBJPROTO.batch */
  int stock; /* 0x54, the amount of the goods in store */
} LCPRODCOL;
extern LCPRODCOL ai_ProdColumns_arr[16]; /* 0x6f5320 */
extern int
    ai_ProductionSelectedInput_val; /* 0x6f5a60, the input goods picked by a click on a column's input picture, 0 = none
                             (ai_ProductionGoodsWindow; LCPRODCOL.selected marks it) */
extern int ai_BauplatzCount; /* 0x6f2688 */
extern int
    ai_DragSavedMaxY; /* 0x6f268c, the mouse bounds kept while the town map is dragged */
extern int ai_DragSavedMinY; /* 0x6f2690 */
extern int
    ai_MapScrollY; /* 0x6f2694, the town map's scroll the key / edge scroll last computed */
extern int ai_DragSavedMaxX; /* 0x6f2698 */
extern int ai_DragSavedMinX; /* 0x6f269c */
extern int ai_MapScrollX;    /* 0x6f26a0 */
extern int
    ai_DragScrollX; /* 0x6f26a4, the map window's scroll when the drag began */
extern int ai_DragScrollY; /* 0x6f26a8 */
extern int ai_DragStartX;  /* 0x6f26b4, the mouse position the drag began at */
extern int ai_DragStartY;  /* 0x6f26b8 */
extern int ai_Dragging;    /* 0x6f26bc, 1 while the town map is dragged */
extern struct D3OBJECT **
    ai_PlacementSites; /* 0x6f26b0, the candidate site list of the running building placement (the map window marks each entry) */
extern char ai_NewsText
    [1024]; /* 0x6f26c8, the shared text buffer of the unit's news messages (txt_Format into it, he_ShowNews reads it) */
extern char ai_NewsSecond
    [1176]; /* 0x6f2ac8, the second text buffer of the news messages that append a part */
extern struct AICHAR *
    ai_InvChar; /* 0x6f2f60, the character whose inventory the inventory child window lists */
/* 0x6f2f64: the transport and equip window statics of the unit. The original's record also held the goods
   reserves' walk's clock, which nothing read, and its cursor (the World's lc_ReserveCursor) */
typedef struct LCSETTINGS {
  /* the escort kind of the last transport order (ai_TransportWindow clears it, the order sets it to the cart's
     AIOBJ.cart.escort) */
  signed char escort;
  int equipRowCount; /* the rows of the equip window in use (ai_UpdateEquipRows counts them each frame) */
} LCSETTINGS;
extern LCSETTINGS lc_Settings; /* 0x6f2f64 */
extern int
    ai_StatsBldCount; /* 0x6f2f80, the rows of the stats panel's building page */
extern int ai_StatsPage; /* 0x6f2f84, the stats panel's page selected last */
extern unsigned short
    ai_StatsChartFlags; /* 0x6f2f88, the charts the statistics panel shows (bit i: the legend row i) */
extern unsigned int
    ai_AmountTab; /* 0x6f2f8c, the open tab of the special-amount window (0 .. 7; 8: no tab has rows) */
extern int
    ai_MasterLetterPage; /* 0x6f2f90, the open page of the master letter window: 0 the work settings, 1 the goods weights */
typedef struct
    LCEXCHROW { /* 0x1c bytes, a row of the money lender's exchange window (16 of them; ai_FillExchangeRows
                   fills them, ai_ClickedExchangeRecord finds the clicked one) */
  int icon;     /* 0x00, the row's input icon (d2_WinOpenInputIcon), -1: none */
  int text;     /* 0x04, its text object (d2_CreateWinText) */
  int name; /* 0x08, the text with the town's name (ai_ShowExchangeRows) */
  int good; /* 0x0c, the currency good of the row (an object of the class 9 in the list,
               gm_Query(list, 1, 4, 9); its name TXT_OBJ_KEIN_OBJEKT_NAME, its icon good + 0xdf), 0: free */
  unsigned char
      town; /* 0x10 (reguild: player), the town slot (ai_Towns) the row names (ai_ShowExchangeRows) */
  char pad11[3];
  int value; /* 0x14, the icon's value, the amount picked (d2_GetObjValue) */
  int available; /* 0x18, the amount the list holds in it (gm_CurrencyDivide) */
} LCEXCHROW;
typedef struct
    LCINVSLOT { /* 8 bytes, a row of the inventory child window (ai_OpenInventoryWindow clears them: -1, 0) */
  int ctl;      /* 0x0, its amount control */
  struct AIOBJ
      *obj; /* 0x4, the inventory object (its id the goods), 0: empty */
} LCINVSLOT;
extern LCEXCHROW ai_StatsMoneyRows_arr
    [16]; /* 0x6f3680, the currency rows of the stats panel's money page */
extern LCINVSLOT
    ai_InvSlots_tbl[6]; /* 0x6f3840, the six rows of the inventory child window */
extern int
    ai_MasterDown; /* 0x6f3870, the master list page's scroll down button */
/* 0x6f3880: the equip window's row table, 32 rows of 0x40 (ai_EquipRowsInit frees every row, ai_UpdateEquipRows keeps
   the rows of the scene characters of the job groups 10 .. 12, ai_EquipWindow lays them out) */
typedef struct
    AIEQUIPSLOT { /* 8 bytes, one equipment slot of a row: a good as an input icon */
  int pic;        /* 0x00, the slot's picture object, -1 none */
  int obj;        /* 0x04, the slot's object, 0 none */
} AIEQUIPSLOT;
typedef struct AIEQUIPROW { /* 0x40 bytes, one row */
  struct AICHAR *ch;        /* 0x00, the scene character shown, 0: a free row */
  int portrait; /* 0x04, the character's portrait picture object (gm_Portrait), -1 none */
  int frame; /* 0x08, the row's frame picture object (picture 0x74c), -1 none */
  int window; /* 0x0c, the row's child window (name, health and skill bars), -1 none */
  AIEQUIPSLOT slot
      [6]; /* 0x10, the six equipment slots: the character's goods as input icons */
} AIEQUIPROW;
extern AIEQUIPROW
    ai_EquipLines[0x20]; /* 0x6f3880, 32 rows; written until 0x6f4080 */
extern int ai_MasterUp; /* 0x6f4080, the master list page's scroll up button */
typedef struct
    LCBLDCARTS { /* 0x28 bytes at 0x6f40a0: the building window's cart list as one object (a common
                    of 40 bytes, 32-aligned; the parts at +4 / +0x1c are not on their own common
                    alignment, ai_ShowBldCarts reaches buttons and texts with one index) */
  int count; /* +0x00, the number of carts in carts (gm_BuildingCarts, at most 3) */
  struct AIOBJ
      *carts[3]; /* +0x04, the carts of the building the cart list shows */
  int buttons
      [3]; /* +0x10, per cart the button to its destination building (picture 5), -1: none */
  int texts[3]; /* +0x1c, per cart its text control, -1: none */
} LCBLDCARTS;
extern LCBLDCARTS ai_stBldCartList; /* 0x6f40a0 */
#define ai_BldCartCount (ai_stBldCartList.count)
#define ai_BldCarts (ai_stBldCartList.carts)
#define ai_BldCartButtons (ai_stBldCartList.buttons)
#define ai_BldCartTexts (ai_stBldCartList.texts)
typedef struct
    LCMASTERROW { /* 0x18 bytes, a row of the stats panel's master list page (128 rows) */
  int pic; /* 0x00, the building type's picture, -1 none */
  int input; /* 0x04, the budget input box, -1 none (ai_PlayerStatsPanel compares its value
                with budget and sends a change to the building and its master) */
  int budgetText;    /* 0x08, the master's budget text, -1 none */
  int nameText;      /* 0x0c, the building's type and name text, -1 none */
  int budget;        /* 0x10, the input box value last sent */
  struct AIBLD *bld; /* 0x14, the building */
} LCMASTERROW;
extern LCMASTERROW ai_MasterRows
    [0x80]; /* 0x6f40e0, the master list page's rows (ai_PlayerStatsPanel fills them) */
extern int ai_StatsBldgRows
    [0x80]; /* 0x6f4ce0, the control of each row of the stats panel's building page (ai_ShowBuildingRows fills them) */
extern int
    ai_MasterBar; /* 0x6f4ee0, the master list page's scroll bar (sv_CreateScrollButtons) */
void ai_OpenInventoryWindow(
    int win, int x, int y, unsigned short charId,
    int text); /* 0x5ba1c0, opens the inventory child window of the character charId */
int ai_UpdateInventoryWindow(
    void); /* 0x5ba290, the inventory child window's frame (1 while goods are picked from it) */
void ai_CloseChildWindow(
    void); /* 0x5ba600, closes the inventory child window */
extern int
    ai_ChildWindowId; /* 0x62c418, the child window ai_OpenInventoryWindow creates and ai_CloseChildWindow removes, -1: none */
extern G9DOMIZIL ai_DomizilTable
    [0x42]; /* 0x62c420, the Domizil goods: 66 entries of 0x1c (id +0, minutes +4, law +8, weight +0xc, mask +0x10, use +0x14, rank +0x18) */

/* 0x6f22e4: the object clicked in the scene (cm.h declares it for the units that include cm.h) */
extern struct D3OBJECT *ai_ClickedObject;
/* 0x6f231c: the permission bits of the player in the building the scene focus is on (bit 0x200 / 0x400
   offer the building's contact plates) */
extern int ai_BuildingPerms;
/* The text slots of the building contacts (the text system fills them at run time). */

/* 0x6f25b8: the local player's character id (the owner field of the building records) */
extern unsigned short ai_PlayerId;

/* the plate text ids of the shop-counter contacts (read by the window code as ints) */

void ai_FreeSettings(void); /* 0x5a8920 */
void ai_FreePicture(void); /* 0x5bc0f0 */

/* declared in other units' headers before (moved to the owner) */
struct AICHAR;
struct ORDMSG;
int ai_DismissalHandler(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5ce950, the dismissal order's ask */
struct AICHAR;
struct ORDMSG;
int ai_BewitchOrder(const struct AICHAR *me,
                    struct ORDMSG *m); /* 0x5cacd0, the bewitch order's ask */
struct AICHAR;
struct ORDMSG;
int ai_DismissOfficeAsk(const struct AICHAR *me, struct ORDMSG *m); /* 0x5ca560 */
int ai_PenanceWindow(const struct AICHAR *me,
                     struct ORDMSG *m); /* 0x5cca40, the penance order's ask */
struct AICHAR;
struct ORDMSG;
int ai_ExpelWorkerWindow(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cbe00, the expel-worker order's ask */
int ai_MiracleWindow(const void *ch, struct ORDMSG *m); /* 0x5cd2e0 */
struct AICHAR;
struct ORDMSG;
int ai_HearingWindow(const struct AICHAR *me,
                     struct ORDMSG *m); /* 0x5cba90, the hearing order's ask */
int ai_ConvertWindow(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cc700, the conversion order's ask */
struct AICHAR;
struct ORDMSG;
int ai_PeaceWindow(const struct AICHAR *me,
                   struct ORDMSG *m); /* 0x5cc2b0, the peace order's ask */
int ai_ChangeProfessionWindow(
    const struct AICHAR *me, struct ORDMSG *m); /* 0x5cd400, the profession change */
int ai_ProfessionJob(const struct AICHAR *me, int group);
int ai_ProfessionCost(const struct AICHAR *me, int group);
struct AICHAR;
struct ORDMSG;
int ai_HatredWindow(const struct AICHAR *me,
                    struct ORDMSG *m); /* 0x5cb4f0, the hatred order's ask */
/* 0x5ce4b0, carries out the interrogation. The port's: show is he_ShowNews from the player's window, he.h he_Notice
   from the AI's branch, which every machine runs */
void ai_Interrogate(const struct AICHAR *me, const struct AICHAR *ch,
                    int (*show)(int pid, int from, char *text, int tflags, int news, char *text2));
int ai_InterrogationWindow(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5ce610, the interrogation order's ask */
int ai_InterrogationWindow1(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cede0, the interrogation order's ask, variant 1 */
int ai_InterrogationWindow2(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cf020, the interrogation order's ask, variant 2 */
int ai_ChooseProfessionWindow(
    const struct AICHAR *parent,
    struct AICHAR *
        child); /* 0x5cf260, the profession chooser: parent apprentices child */
int ai_UniversityWindow(
    const struct AICHAR *parent,
    struct AICHAR *
        child); /* 0x5cf4f0, the university window: the player sends child to study */
struct AICHAR;
struct ORDMSG;
int ai_LawPrivilegeWindow(const struct AICHAR *me, struct ORDMSG *m); /* 0x5ca150 */
struct AICHAR;
struct ORDMSG;
int ai_MisappropriationWindow(const struct AICHAR *me,
                              struct ORDMSG *m); /* 0x5ca860 */
struct ORDMSG;
int ai_CourtshipWindow(
    const struct AICHAR *ch,
    struct ORDMSG *m); /* 0x5c6d00, the courtship order's ask */
int ai_FaithAccusationWindow(
    const struct AICHAR *me,
    struct ORDMSG *
        m); /* 0x5ce1a0, the accusation by faith (ai_AccusationWindow's twin) */
int ai_AccusationWindow(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cde90, the accusation order's ask */
void ai_ShowCharacterNews(struct AICHAR *cRec, char *text); /* 0x5a9110 */
void ai_ShowEvidenceVoidNews(struct AICHAR *toldRec,
                             struct AICHAR *culpritRec); /* 0x5a9430 */
void ai_NoticeEvidenceVoid(struct AICHAR *told, struct AICHAR *culprit);
/* the port's: ai_ShowTributeClaimNews (0x5a8d80) by he_Notice, for a computer's claim, which every machine runs */
void ai_NoticeTributeClaim(struct AICHAR *collector, struct AICHAR *payer);
void ai_ShowSermonNews(struct AICHAR *owner, struct AICHAR *target, int bld); /* 0x5a8e10 */
void ai_TellGraveNeglect(struct AICHAR *plRec, int bld); /* 0x5a9690 */
void ai_NotifySale(
    struct AICHAR *owner, struct AICHAR *buyer, int bld, int size, int price,
    int share); /* 0x5a96e0, the grave sale news to the graveyard's owner */
void ai_TellGravesPaid(struct AICHAR *plRec, int bld, int paid,
                       int sum); /* 0x5a9780 */
void ai_DomizilMessage12(
    struct AICHAR *ch, struct AIBLD *b,
    int n); /* 0x5a9e40, posts the Domizil message 12 (text 0x4071 + n) about the building b to the character ch */
struct AICHAR;
struct ORDMSG;
int ai_MedicusHandler(
    const struct AICHAR *ch,
    struct ORDMSG *
        m); /* 0x5c8bc0, the medicus order's ask (ord_MedicusOrder); m is not read */
int ai_DivorceDialog(
    const struct AICHAR *ch,
    struct ORDMSG *
        m); /* 0x5c8ef0, the divorce order's ask (ord.c 0x4f5800); m is not read */
int ai_WorkerDismissalWindow(const void *ch, struct ORDMSG *m); /* 0x5ce7f0 */
typedef struct
    AMOUNTCFG { /* 0x50 bytes, the config of the special-amount menu ai_AmountMenu (lc.c) */
  int flags; /* +0x00, 1 / 0x20400 / 0x2040a .. (the gypsy windows: 1) */
  int mode; /* +0x04, 0x400: the partner filter bits (lc.c ai_PassesPartnerFilter) */
  unsigned int classMask
      [2]; /* +0x08, the building classes 0 .. 63 (lc.c ai_PassesBuildingFilter) as two
              words: 0x1a7fdfbb6 (the gypsy windows, gypsyFilter's halves), 0x1a07c43a0 (the
              sabotage); the map pick's callers write the halves in any order, so the
              record has no __int64 (it sits at +0xc in LCMAPWIN) */
  int kind;     /* +0x10, 6 */
  int option14; /* +0x14, 2 in the blood revenge window (meaning not derived) */
  int lockSecond; /* +0x18, nonzero: ai_AmountMenu leaves its second button (picture 0x599)
                     without input (ai_GuildLevel3Entry sets it) */
  unsigned short ids
      [16]; /* +0x1c, the character ids the menu leaves out / lists, 0xffff = none */
  char pad3c[4];
  int liking; /* +0x40, nonzero: ai_PassesPartnerFilter wants the liking in [likingMin, likingMax] */
  float likingMin; /* +0x44 */
  float likingMax; /* +0x48 */
  int option4c; /* +0x4c, 0x727 (the sabotage menu, the graveyard's fog target pick), 0x71f
                   (ai_HandleMapKey's pick; meaning not derived) */
} AMOUNTCFG;
typedef struct
    LCMAPMARK { /* 0x18 bytes, a mark of the town map (LCMAPWIN.marks, rt's building marks) */
  int ctrl;          /* 0x00, its picture control, -1: not placed yet */
  struct AIBLD *bld; /* 0x04, the building it marks */
  int cellX; /* 0x08, its scene cell (d3_GetHeightAt); once placed its pixel */
  int cellZ; /* 0x0c */
  float x;   /* 0x10, its town map pixel (ai_MapCellToScreen) */
  float y;   /* 0x14 */
} LCMAPMARK;
typedef struct
    LCMAPWIN { /* 0x27ac bytes, the town map window's record (ai_MapPick's local, rt's route editor) */
  int view;    /* 0x000 */
  unsigned int
      flags; /* 0x004, 4: show the ambush spots, 8: the building placement sites */
  int screen; /* 0x008, the map window */
  AMOUNTCFG
  req; /* 0x00c, the request record (ai_MapPick's req): its filter greys the buildings
          out (ai_PassesMapPickFilter) */
  char name[0x68]; /* 0x05c, the title */
  char pad0c4[0x18];
  LCMAPMARK marks[0x100]; /* 0x0dc, the buildings, sorted by their scene row */
  int controls
      [0x300]; /* 0x18dc, the control objects, -1 free (ai_BuildTownMap clears them,
                  ai_CloseMapWindow removes them) */
  int siteCtrls
      [0x80]; /* 0x24dc, the controls of ai_PlacementSites' entries (flag 8; the original writes up to 0x100) */
  int spotCtrls
      [0x10]; /* 0x26dc, the controls of the ambush spots found (flag 4), packed */
  char pad271c[0x80];
  int scrolled; /* 0x279c, nonzero: the last frame dragged or key-scrolled the map (ai_UpdateTownMap) */
  unsigned long
      scrollTime; /* 0x27a0, d3_Time of the last scroll; the mark info waits 75 ms after it */
  int nMarks; /* 0x27a4 */
  struct D2SURF *
      tile; /* 0x27a8, the background tile the open saved (d2_BackgroundTile) */
} LCMAPWIN;
void ai_MapCellToScreen(
    LCMAPMARK *m, int originX,
    int originY); /* 0x5a6b70, the town map pixel of a mark's scene cell */
void ai_BuildTownMap(
    LCMAPWIN *m); /* 0x5a6cb0, places the marks of the town map window */
int ai_OpenTownMap(LCMAPWIN *m); /* 0x5a78a0, opens the town map window */
void ai_UpdateTownMap(
    LCMAPWIN *m); /* 0x5a7cd0, the town map window's per-frame update */
void ai_CloseMapWindow(LCMAPWIN *m); /* 0x5a82f0 */
const G7GRP *ai_FindItemGroup(
    const struct AIBLD *
        bld); /* 0x5a84d0, the item group (am_types.h G7GRP) of a building's type byte, 0 when none */
/* 0x5a9470, the gypsys' delivery news of the sender from (a character) about its n targets to. The port's: show is
   he_ShowNews where one machine runs the caller (the player's window), he.h he_Notice where every machine does */
void ai_GypsyDeliveryText(const struct AICHAR *from, int n, const struct AICHAR **to,
                          int (*show)(int pid, int from, char *text, int tflags, int news, char *text2));
struct AICHAR;
struct ORDMSG;
int ai_BlackmailBuildingListener(const struct AICHAR *me,
                                 struct ORDMSG *m); /* 0x5c9550 */
struct AICHAR;
struct ORDMSG;
int ai_BlackmailContact(const struct AICHAR *me, struct ORDMSG *m); /* 0x5c9c50 */
struct AICHAR;
struct ORDMSG;
int ai_IntimidateContact(const struct AICHAR *me, struct ORDMSG *m); /* 0x5c9ff0 */
int ai_CounterEspionage(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cae00, the counter-espionage order's ask */
int ai_SeatSwapWindow(
    const struct AICHAR *me,
    struct ORDMSG *m); /* 0x5cb250, the seat swap order's ask */
int ai_AmountLimit(int param_1, int param_2, int param_3,
                   int *param_4); /* 0x5bd060 */
void ai_FamilyTreeWindow(int netId, unsigned char flags, intptr_t caption,
                         int callId); /* 0x5c4150, the family tree window */
struct AICHAR;
void ai_CharInfoPanel(struct AICHAR *chr,
                      int other); /* 0x5c5310, the character info panel */
void ai_ShowOfficeNews(struct AICHAR *holder,
                       struct AICHAR *ownerRec); /* 0x5a8cb0 */
typedef struct
    LCAMOUNTROW { /* 0x38 bytes, one row of the special-amount list (ai_AmountRowStatus /
                     ai_AmountRow / ai_DrawAmountRow; the lists of lc / cmscene / menu / he / svtip) */
  const struct AICHAR *rec; /* 0x00, the character the row shows (0 = empty) */
  int ctl
      [2]; /* 0x04, the row's controls (ai_AmountRow): the frame picture, the liking slider */
  int office; /* 0x0c, of a vacant seat: its office, the text 0x253 + it (ai_ShowOfficeRows) */
  int x;      /* 0x10 */
  int y;      /* 0x14 */
  int portrait; /* 0x18, the portrait picture (ai_ShowAmountRows) */
  int icons[4]; /* 0x1c, the icons in the frame's corners (ai_ShowAmountRows) */
  int x2c; /* 0x2c, a value the row's text shows (the evidence book: the evidence count) */
  int pickable; /* 0x30, nonzero: the row's frame takes clicks (ai_AmountRow) */
  int x34; /* 0x34, a second value (the evidence book: the open evidence) */
} LCAMOUNTROW;
int ai_AmountRow(int x, int y, int win, int font, struct LCAMOUNTROW *row,
                 int titled); /* 0x5be3b0, one row of a special-amount list */
int ai_AmountRowStatus(
    struct LCAMOUNTROW
        *row); /* 0x5be1d0, the corner icons of a special-amount row */
int ai_DrawAmountRow(
    int x, int y, int win,
    struct LCAMOUNTROW
        *row);           /* 0x5be720, a compact special-amount row at (x, y) */
void ai_GameFrame(void); /* 0x591520 */
void ai_DropObjectAt(struct D3OBJECT *obj,
                     struct D3VECTOR *target); /* 0x58feb0 */
void ai_ShowPurchaseNews(struct AICHAR *buyer, struct AICHAR *ownerRec,
                         struct AIBLD *bld, int value); /* 0x5a8c50 */
void ai_NotifyPlayerOfChar(struct AICHAR *cRec,
                           struct AICHAR *pRec); /* 0x5a9170 */
void lc_UpdateGoodsReserves(void);               /* 0x5ba750 */
int ai_DrawSettingGood(struct AIBLD *param_1);   /* 0x5a8870 */
float ai_SettingFactor(struct AIBLD *param_1);   /* 0x5a88e0 */
void ai_ShowFeudPeaceNews(struct AICHAR *param_1,
                        struct AICHAR *param_2); /* 0x5a8ee0 */
void ai_ShowFeudWarningNews(struct AICHAR *param_1,
                     struct AICHAR *param_2); /* 0x5a8f90 */
void ai_ShowFeudWarNews(struct AICHAR *param_1,
                        struct AICHAR *param_2);             /* 0x5a9050 */
int ai_GoodFitsBuilding(void *ch, int good);                 /* 0x5bb2d0 */
int ai_FindBauplaetze(char *prefix, struct D3OBJECT **list); /* 0x58f7a0 */
#define LC_BUILD_SITES 0x100 /* ai_FindBauplaetze's list */
#define LC_BUILD_NAME 0x40  /* ai_BuildingName's name */
#define LC_MODELS 128     /* the models of a building kind lc_GebaeudeAusrichten looks for */
#define LC_MODEL_PATH 0x60 /* the length of a model's path */
int lc_BuildingModels(int kind, char names[][LC_MODEL_PATH]);
/* ai_ConstructionWindow's group buttons, ai_BuildGroup, a building class (gm_BuildingClass) 1 .. LC_BUILD_GROUPS - 1:
   the resources (forest, quarry, mine: leased, never built) and the guild houses have none; the town's buildings
   need the office of the mayor or the builder, the town guard's a title of the guard */
#define LC_BUILD_GROUPS 10
#define LC_BUILD_GROUP_RESOURCES 2
#define LC_BUILD_GROUP_TOWN 3
#define LC_BUILD_GROUP_GUILDS 5
#define LC_BUILD_GROUP_GUARD 7
int lc_BuildGroupOpen(int group);
void lc_SendConstruction(int kind, int group, struct D3OBJECT *site, const char *model);
int lc_SendMasterHire(const struct AIBLD *bld, int room); /* lcamt.c */
/* the store window's (lcdom.c ai_StorageWindow) prices, its capacity's end and the rows of ai_NewStorageSlotWindow's
   slots, its choice; LC_STORE_CAPACITY, the window's other order, its capacity's upgrade (pcmd.h pcmd_OrderStore) */
#define LC_STORE_SLOT_PRICE 0x1f40
#define LC_STORE_CAPACITY_PRICE 0x3200
#define LC_STORE_CAPACITY_MAX 3
#define LC_STORE_ROW_FIRST 1
#define LC_STORE_ROW_SECOND 2
#define LC_STORE_CAPACITY 3
/* the port's: ai_StorageWindow's parts, for the test player (testplay.c) as well. The store the window shows for bld
   and its list (0: the list of the building's room 2, else its own); 0 none */
struct AIOBJ *lc_StoreOf(struct AIBLD *bld, struct AIOBJ *list);
/* whether ai_NewStorageSlotWindow offers the slot of the row: its level and the slots on order below the type's
   limit */
int lc_StoreSlotOffered(struct AIBLD *bld, struct AIOBJ *store, int row);
/* whether the capacity button is enabled: below LC_STORE_CAPACITY_MAX, no upgrade running, not in the tutorial */
int lc_StoreCapacityOffered(struct AIBLD *bld, struct AIOBJ *store);
/* the slot of the row (the first button, ai_NewStorageSlotWindow's choice) and the capacity upgrade (the second,
   confirmed), each the player command pcmd_OrderStore, waited for; its slot state */
int lc_BuyStoreSlot(struct AIBLD *bld, struct AIOBJ *store, int row);
int lc_BuyStoreCapacity(struct AIBLD *bld, struct AIOBJ *store);
/* the port's: the purchases of the windows whose figures the round report shows (the player command round_spending),
   for the test player (testplay.c) as well. A building's carts at most (lcdom.c ai_BuyCartWindow); the price of a new
   cart of the kind (0 .. 2, the item ob_KARREN + kind) and its purchase, paid by the player and moved to bld */
#define LC_CARTS_MAX 3
#define LC_CART_KINDS 3
int lc_CartPrice(int kind);
void lc_BuyCart(struct AIBLD *bld, int kind);
/* the building windows' sends (lcdom.c): the sale of bld for the price (ai_SellBuildingWindow), its withdrawal
   (ai_WithdrawSaleWindow) and the room upgrade of the goods good paid at the price (ai_RoomUpgradeWindow) */
void lc_SellBuilding(struct AIBLD *bld, int price);
void lc_WithdrawSale(struct AIBLD *bld, struct HEEVENT *sale);
void lc_UpgradeRoom(struct AIBLD *bld, int good, int price);
/* the bank windows' sends (lc.c): the credit offer taken by c (ai_NewCreditWindow), the message's slot; the loan paid
   back (ai_RepayLoan), its end's slot, -1 for one ended; the money messenger of the amount of the bank's money good
   good to the town slot player (ai_MoneyMessengerWindow) */
struct ORDCREDIT;
struct HEEVENT;
int lc_TakeCredit(struct AIBLD *bank, struct AICHAR *c, const struct ORDCREDIT *offer);
int lc_RepayLoan(struct AIBLD *bank, struct HEEVENT *loan);
void lc_SendMoneyMessenger(struct AIBLD *bank, int good, int amount, unsigned char town);
/* the offers' and the ceremonies' sends: the player's offer of the price for another master's building
   (lcdom.c ai_BuyBuildingOfferWindow), his bribe of the amount to the jailer (townwin.c ai_DungeonBribeWindow), the
   master exam of ch (lc.c ai_MasterExamWindow), the talent window's price and training (lcdom.c ai_TalentWindow) */
void lc_OfferForBuilding(struct AIBLD *bld, int price);
void lc_BribeJailer(struct AICHAR *jailer, int amount);
void lc_TakeMasterExam(struct AICHAR *ch);
int lc_TalentPrice(int talent);
void lc_TrainTalent(int talent, int price);
/* ai_RenovationWindow's buttons: a quarter, half or all of the points bld lacks; the part's cost and points, and the
   renovation the player pays from his own money */
#define LC_RENOVATE_QUARTER 0
#define LC_RENOVATE_HALF 1
#define LC_RENOVATE_ALL 2
int lc_RenovationCost(struct AIBLD *bld, int part, int *points);
void lc_Renovate(struct AIBLD *bld, int points, int cost);
/* lc.c ai_TechTreeWindow's research or upgrade of the goods good paid in goods (AIOBJPROTO.noSale 0): its price by the
   difficulty, and its purchase into the workshop rec of b, confirmed, by b's owner or the town's treasury; the
   research message's send slot */
int lc_TechPrice(int good);
int lc_BuyTech(struct AIBLD *b, struct AIOBJ *rec, int good);
/* the personnel books' buttons (lcdom.c): the hire of the applicant row row for the worker walking to the room room
   (the player command pcmd_HireWorker, staff HE_HIRE_APPRENTICE or HE_HIRE_MERCENARY), the fire of c and his
   promotion */
void lc_HireWorker(struct AIBLD *bld, int row, struct AIOBJ *room, int staff);
void lc_FireWorker(struct AIBLD *bld, struct AICHAR *c);
void lc_PromoteWorker(struct AIBLD *bld, struct AICHAR *c);
/* the production window's parts (lc.c ai_ProductionWindow): its columns' goods, goods[0 .. n) and the kinds of
   room's goods not among them (each once, at most LC_PRODUCTION_COLUMNS), their count; the text of the box refusing
   the order of good (no room in store for a batch, an input short), 0 none; and the job of good of bld, found or
   ordered and waited for, 0 none */
#define LC_PRODUCTION_COLUMNS 16
int lc_ProductionGoods(struct AIOBJ *room, int *goods, int n);
int lc_ProductionRefusal(struct AIOBJ *store, int good);
struct HEEVENT *lc_ProductionJob(struct AIBLD *bld, struct AIOBJ *store, int good);
/* the courtship's confirm (lcamt.c ai_CourtshipConfirm): the courtship message of the player and the character
   partner, waited for; its slot state */
int lc_SendCourtship(const struct AICHAR *partner);
#define LC_COURTSHIP_CANDIDATES 9 /* the most ai_FindCandidateIds finds, ai_CourtshipListWindow's rows */
void ai_FindCandidateIds(const struct AICHAR *p, int *n, int *out); /* 0x5c64c0, lcamt.c */
/* the order numbers of the privileges panel (ord.c ord_OrderHandlers) whose windows the test player runs */
enum { LC_ORDER_MEDICUS = 2, LC_ORDER_INSULT = 8, LC_ORDER_DIVORCE = 14, LC_ORDER_DEPOSE = 18,
       LC_ORDER_EMBEZZLE = 33, LC_ORDER_DISMISSAL = 50 };
/* the action points the orders' windows ask (sv_CheckActionPoints) */
#define LC_MEDICUS_COST 2
#define LC_DIVORCE_COST 8
#define LC_INSULT_COST 2
#define LC_EMBEZZLE_COST 4
#define LC_DISMISSAL_COST 8
#define LC_MEDICUS_TEXT 0x400 /* the medicus window's answer (lc_PayMedicus) */
/* the port's: the buttons' code of the orders' windows, for the test player (testplay.c) as well; each waits for its
   own message and returns its slot state. The medicus' yes (lcamt.c ai_MedicusHandler): ch pays and in one of two
   cases is cured and paid the price, text gets the window's answer (LC_MEDICUS_TEXT bytes) */
int lc_PayMedicus(const struct AICHAR *ch, int price, char *text);
int lc_MedicusPrice(const struct AICHAR *ch); /* the price the medicus window offers: 2 % of ch's worth */
/* the divorce's first button (ai_DivorceDialog): ch and its spouse part, the spouse paid the price */
int lc_Divorce(const struct AICHAR *ch, const struct AICHAR *spouse, int price);
int lc_DivorcePrice(const struct AICHAR *ch); /* the price the divorce window asks: 8 % of ch's worth */
/* the insult letter's first button (ai_BlackmailContactWindow) of the player to the victim; text1 / text2 get its two
   drawn texts */
int lc_SendInsult(const struct AICHAR *victim, unsigned short *text1, unsigned short *text2);
/* what the embezzlement (ai_MisappropriationWindow) of the office holder owner yields, drawn once per window */
int lc_EmbezzleSum(const struct AICHAR *owner);
/* its first button: me takes the sum, owner's embezzlement marked used */
int lc_Embezzle(const struct AICHAR *me, const struct AICHAR *owner, int sum);
/* the deposition's pick (ai_DismissOfficeAsk) of ch, whose office is held: the group "absetzen" of me for owner; the
   group's slot state */
int lc_DeposeOffice(const struct AICHAR *me, const struct AICHAR *owner, const struct AICHAR *ch);
#define LC_OFFICE_CANDIDATES 6 /* the most offices the town hall's list shows (ai_OfficeApplicationWindow) */
#define LC_OFFICE_APPLICANTS 4 /* the applicants an office takes (ai_OfficeApplicantsWindow's button) */
/* the applicants window's apply button (townwin.c ai_OfficeApplicantsWindow) of me for the office kind office */
int lc_ApplyForOffice(const struct AICHAR *me, unsigned int office);
/* the dismissal's first button (trialwin.c ai_DismissalHandler): me has the office record office freed */
int lc_DismissOfficeHolder(const struct AICHAR *me, struct AMTOFFICE *office);
int ai_InventoryHas(const struct AICHAR *ch, int id);              /* 0x5ba6b0 */
void ai_ObjectAngle(void *out_, struct D3OBJECT *plot);      /* 0x58fd90 */
void ai_ObjectPosition(struct D3VECTOR *out,
                       struct D3OBJECT *plot); /* 0x58fd40 */
/* 0x5a8b80, 0x5a8c00. The port's: show is he_ShowNews from the player's window, he_Notice from a computer's execute,
   which every machine runs (amr_b.c ai_ExecuteBuyIndulgence) */
void ai_ShowIndulgenceNews(const struct AICHAR *buyer, const struct AICHAR *ownerRec, struct AIBLD *bld, int share,
                           int amount,
                           int (*show)(int pid, int from, char *text, int tflags, int news, char *text2));
void ai_ShowPaymentNews(const struct AICHAR *buyer, const struct AICHAR *ownerRec, struct AIBLD *bld,
                        int (*show)(int pid, int from, char *text, int tflags, int news, char *text2));
struct G9DOMIZIL *ai_FindUsableGood(int id); /* 0x5ba620 */
int ai_PassesPartnerFilter(
    unsigned short me, unsigned short id, struct AMOUNTCFG *cfg,
    int unused); /* 0x5c33c0, whether id passes the amount menu's partner filter cfg for me */
int ai_PassesBuildingFilter(
    const struct AICHAR *me, struct AMOUNTCFG *cfg,
    struct AIBLD *
        bld); /* 0x5c37a0, whether bld passes the amount menu's building filter cfg for me */
struct G8USE;
int ai_UseGood(
    struct AICHAR *ch,
    struct G8USE *
        use); /* 0x5cf8a0, uses a Domizil good: ch the character, use the request (am.h G8USE) */
void ai_SendSwapText(struct AICHAR *param_1, struct AICHAR *param_2,
                     struct AICHAR *param_3); /* 0x5a9330 */


int ai_CourtshipRounds(
    int idA,
    int idB); /* 0x5c6620, the courtship rounds the suitor idA needs for idB (2 .. 15) */
int ai_ApplyTrialStep(
    const struct AICHAR *ch,
    int skill); /* 0x5d08c0, raises a skill of ch by a trial step (skill 0 .. 4) */
int ai_IsBuildingOpen(
    struct AIBLD *b, unsigned int *open,
    unsigned int *
        close); /* 0x59e170, whether b is open now, its hours to *open / *close */
int ai_LiquidateAssets(
    int to, struct AICHAR *ch, int amount,
    char *
        note); /* 0x5b92e0, sells ch's assets for the amount, the receipt note */
int ai_BuildingHasItem(
    struct AIBLD *bld,
    int id); /* 0x5ba700, whether bld holds an item of the type id */
int ai_CartAtBuilding(
    struct AIBLD *bld,
    struct AIOBJ *cart); /* 0x5ae8e0, whether the cart is at its building */
/* the transport window's (lcdom.c): a running transport of the cart due now, and the order of the cart from one
   building to another for the character who, its escort's fee */
void ai_TransportOrderDue(struct AIOBJ *cart);
int ai_SendTransportOrder(unsigned int who, struct AIOBJ *cart, struct AIBLD *from, struct AIBLD *to);
unsigned short ai_DomizilGoodInRange(
    int from,
    int to); /* 0x5a9f10, a Domizil entry whose rank lies in from .. to */

/* the unit's own contact listeners and window openers (defined in lc.c after their callers) */
void ai_UpdateProdColumns(int win, int part, int ncols, struct AIOBJ *store,
                          int mode); /* 0x58cc10 */
int ai_UpdateProdGoodsList(struct AIBLD *bld,
                           struct AIOBJ *store);                /* 0x58d720 */
void ai_MarketStandListener(struct AIBLD *market);              /* 0x59a800 */
void ai_EnterBuilding(struct AIBLD *b, int mainRoom);           /* 0x59e420 */
/* the port's: the room a building's panel shows, this machine's own (lc.c) */
unsigned short ai_PanelRoom(const struct AIBLD *b);
void ai_SetPanelRoom(const struct AIBLD *b, unsigned short room);
void ai_ResetPanelRooms(void);
void ai_EnterOwnBuilding(struct AIBLD *b);                      /* 0x59ee40 */
void ai_TownCashContact(struct AIBLD *bld, struct AIOBJ *room); /* 0x59fca0 */
void ai_TownHallContact(struct AIBLD *building,
                        struct AIOBJ *room);                   /* 0x59fd30 */
void ai_LawBookContact(struct AIBLD *bld, struct AIOBJ *room); /* 0x5a07d0 */
void ai_GuildLevel2Listener(struct AIBLD *building,
                            struct AIOBJ *room); /* 0x5a18d0 */
void ai_GuildLevel3Listener(struct AIBLD *building,
                            struct AIOBJ *room); /* 0x5a1960 */
void ai_GuildLevel1Listener(struct AIBLD *building,
                            struct AIOBJ *room); /* 0x5a1a60 */
void ai_ConfessionListener(struct AIBLD *building,
                           struct AIOBJ *room); /* 0x5a2de0 */
void ai_ProductionWriteContact(struct AIBLD *building,
                               struct AIOBJ *room); /* 0x5a36c0 */
void ai_ChurchListener(struct AIBLD *building,
                       struct AIOBJ *room);                       /* 0x5a3810 */
void ai_ChurchContact(struct AIBLD *building, struct AIOBJ *arg); /* 0x5a39b0 */
void ai_DungeonContact(struct AIBLD *building,
                       struct AIOBJ *room); /* 0x5a3b20 */
void ai_DungeonBribeListener(struct AIBLD *bld,
                             struct AIOBJ *room); /* 0x5a3df0 */
void ai_DungeonEmptyListener(struct AIBLD *building,
                             struct AIOBJ *room); /* 0x5a3ef0 */
void ai_ThievesGuildListener(struct AIBLD *building,
                             struct AIOBJ *room); /* 0x5a4d40 */
void ai_ThievesGuildEmptyListener(struct AIBLD *building,
                                  struct AIOBJ *room); /* 0x5a4f50 */
void ai_StorageContact(struct AIBLD *building,
                       struct AIOBJ *room); /* 0x5a4f70 */
void ai_TrainingContact(struct AIBLD *building,
                        struct AIOBJ *room); /* 0x5a5080 */
void ai_KidnapContact(struct AIBLD *building,
                      struct AIOBJ *room);                        /* 0x5a5bc0 */
void ai_CityWatchListener(struct AIBLD *bld, struct AIOBJ *room); /* 0x5a67a0 */
void ai_GuildHallListener(struct AIBLD *bld, struct AIOBJ *room); /* 0x5a6920 */
void ai_TrainingRoomListener(struct AIBLD *bld,
                             struct AIOBJ *room); /* 0x5a6a90 */
int ai_OpenTransportSell(struct AIBLD *building); /* 0x5af1b0 */
int ai_OpenTransport(
    struct AIBLD *
        building); /* 0x5af1a0, the transport list of the building (ai_TransportWindow mode 1) */
struct D3OBJECT *ai_CreateCityPoint(
    char *
        city); /* 0x59a2c0, creates the city point object of a town, 0 when its dummy is missing */
void ai_LoadTownMap(
    void); /* 0x5b2090, loads the town map picture of the own player */
int ai_OpenTransportBuy(struct AIBLD *building); /* 0x5af1c0 */
/* ai_MapPick's callback: the picked building and the building of its mark (the same); its result is not read */
typedef int (*LCMAPPICK)(struct AIBLD *place, struct AIBLD *target);
/* ai_MapPickSpot's: the picked spot's name, twice */
typedef int (*LCSPOTPICK)(char *spot, char *place);
void *ai_MapPick(unsigned int flags, AMOUNTCFG *req, char *name, LCMAPPICK cb,
                 int unused);                     /* 0x5b2180 */
void *ai_MapPickSpot(char *name, LCSPOTPICK cb); /* the port's: ai_MapPick with flags 4, the ambush spots */
void ai_OpenRobberBribe(struct AIBLD *bld); /* 0x5b4bf0 */
int ai_DrohbriefWindow(struct AIBLD *bld);  /* 0x5b4fb0 */
void ai_LeftAlignedText(char *text, int x, int y, int w,
                        int font); /* 0x5bd1f0 */
const struct AICHAR *ai_SpecialAmountListWindow(int kind, struct AMOUNTCFG *filter,
                                          char *caption, char *caption2,
                                          int (*pick)(const struct AICHAR *,
                                                      int)); /* 0x5bea50 */
const struct AICHAR *
ai_SpecialAmountWindow(struct AMOUNTCFG *filter, char *caption, int tab,
                       int (*pick)(const struct AICHAR *, int)); /* 0x5c0970 */
int ai_PassesMapPickFilter(const struct AICHAR *me, struct AMOUNTCFG *cfg,
                           struct AIBLD *bld); /* 0x5c39a0 */
int ai_GiftWindow(const struct AICHAR *giver, struct AICHAR *chr);     /* 0x5c6050 */
void ai_HandleMapKey(void);     /* 0x591170, a key of the map window */
void ai_InventoryPanel(void);   /* 0x5bac10, the inventory panel */
void ai_PlayerStatsPanel(void); /* 0x5bcc70, the player's stats panel */
void ai_BuildingDetailWindow(const struct AIBLD *bld); /* 0x5bc790, a building's balance (the stats panel's row) */
void ai_CityStatsPanel(void);   /* 0x5c7f00, the city's stats panel */
void ai_PlayerComparePanel(
    void);                     /* 0x5c82f0, the two players' comparison panel */
void ai_PrivilegesPanel(void); /* 0x5c8640, the privileges panel */
#endif
