/* ai.h's building record and building type for the units that read buildings without the rest of ai.h (he.c): types only.
   ai.h includes it. */
#ifndef AI_BLD_H
#define AI_BLD_H
#include "ai_types.h" /* AITIME */
struct D3OBJECT;
struct G15PLANT;
#pragma pack(push, 1)
typedef struct
    AIWORKSET { /* 0x10 bytes, a building's work settings (AIBLD.workSet), AICHAR.flags1b4 .. target */
  unsigned int
      flags; /* 0x0, the order flags (AICHAR.flags1b4; ls_ReadBuildings sets bit 0 for saves
                below 0x10043) */
  int budget; /* 0x4, AICHAR.budget */
  int prod;   /* 0x8, AICHAR.prod */
  int target; /* 0xc, AICHAR.target, a building id or -1 */
} AIWORKSET;
/* the order flags of the work settings (AIWORKSET.flags, AICHAR.flags1b4) that the master letter's checkboxes set
   (lcamt.c ai_ShowWorkSettingsPage, the texts TXT_MN_MEISTERBRIEF_MENU_AKTIV .. _UPGRADES); the higher bits of
   AICHAR.flags1b4 are the local AI's marks */
#define AI_WORK_ORDER_ACTIVE 0x1   /* the master runs the building (ai.c ai_RunSharedMasters), not its owner */
#define AI_WORK_ORDER_STAFF 0x2    /* hires the staff of a player's building (ai.c ai_UpdateStaff) */
#define AI_WORK_ORDER_CARTS 0x4    /* buys the carts of a player's building (ai.c ai_MeisterCollectTrans) */
#define AI_WORK_ORDER_UPGRADES 0x8 /* buys a player's building its upgrades (ai.c ai_BuyUpgrade) */
#define AI_WORK_ORDERS 4           /* the checkboxes, one a flag from AI_WORK_ORDER_ACTIVE on */
/* AIBLD.condition of a new building (f3gmt.c), kept up to it (gm_ChangeBuildingCondition) */
#define AI_BLD_CONDITION_MAX 100
/* the staff kind the mercenary book hires (lcdom.c ai_MercenaryBook), where the personnel book hires its type's
   apprenticeKind */
#define AI_STAFF_MERCENARY 0x13
/* marks of a building's works (AIBLD.marks), each set and cleared by messages of its event's machine; 0x8 and
   0x10 have no setter (only the building menu's demolish button tests them, lcdom.c), 0x4000 and 0x8000 no use */
#define AIBLD_FL_UNBUILT 0x1  /* under construction until the building event clears it (he_b.c) */
#define AIBLD_FL_FOR_SALE 0x2 /* up for sale (he_AllocBuildingSale .. the sale, cm.c cm_CheckOwnership's test) */
#define AIBLD_FL_REPAIR 0x4   /* under repair (he_AllocRepair .. he_RunRepair) */
#define AIBLD_FL_UNKENDUNK 0x20 /* ob_UNKENDUNK laid out (usegood.c), halves the production (he_b.c) while it works */
#define AIBLD_FL_UPGRADE 0x40 /* being upgraded (he_AllocUpgrade .. he_RunUpgrade) */
#define AIBLD_FL_ROOM_UPGRADE 0x80 /* a room being upgraded (he_AllocRoomUpgrade .. he_RunRoomUpgrade) */
/* the owner paid the protection money: the protection event's next ask finds it paid (he_person.c
   he_RunProtection), its end clears it */
#define AIBLD_FL_PROTECTED 0x100
/* a purchase offer (the building purchase event 0x21) waits for the master's answer */
#define AIBLD_FL_PURCHASE_OFFER 0x200
/* to be demolished (he_AllocDemolish .. he_RunDemolish): no longer enterable (lc.c), its windows close */
#define AIBLD_FL_DEMOLISH 0x400
#define AIBLD_FL_AUDITED 0x800 /* audited this round (he_StartAudit): no second audit (crimewin.c) */
/* the Domizil good 0x298 used this round (usegood.c ai_UseGoodStaffBonus): 0.1 more production factor
   (gm_StaffFactor, he_b.c) */
#define AIBLD_FL_STAFF_BONUS 0x1000
/* heated this round (usegood.c ai_UseGoodHeatBuilding): no winter halving of the herbs (he_c.c, he_grave.c) */
#define AIBLD_FL_HEATED 0x2000
/* the marks of a round, cleared at the round settlement (main_SettleRound) */
#define AIBLD_FL_ROUND_MARKS (AIBLD_FL_AUDITED | AIBLD_FL_STAFF_BONUS | AIBLD_FL_HEATED)
typedef struct
    ORDCREDIT { /* 12 bytes, a credit offer of a bank (gm_GetCreditOffers) */
  int amount;   /* 0x0, the sum lent; -1 = the slot is taken */
  int term;     /* 0x4, 2 .. 7 */
  int interest; /* 0x8 */
} ORDCREDIT;
/* a bank's fees in percent (AIBLD.messengerFee, AIBLD.exchangeFee): the fees window's sliders (lc.c
   ai_ExchangeFeesWindow) */
#define AI_BANK_FEE_MIN 3
#define AI_BANK_FEE_MAX 0xf
/* a bank's interest rate in percent (AIBLD.interest): the credit release window's slider (lc.c
   ai_CreditReleaseWindow) */
#define AI_BANK_INTEREST_MIN 5
#define AI_BANK_INTEREST_MAX 0x28
/* a building's wage rate in percent (AIBLD.wageRate): the personnel book's slider (lcdom.c ai_PersonnelBook) */
#define AI_WAGE_RATE_MIN 0x32
#define AI_WAGE_RATE_MAX 0x96
/* the longest name a player gives a building (AIBLD.name): the building window's input (lcdom.c ai_BuildingWindow) */
#define AI_BUILDING_NAME_MAX 0x10
/* a master's budget as the player enters it, in the player's currency (gm_ConvertMoney of AIBLD.budget): the master
   letter's budget counter (lcamt.c ai_ShowWorkSettingsPage) and the masters page of the statistics (lcdom.c) */
#define AI_MASTER_BUDGET_MIN 1000
#define AI_MASTER_BUDGET_MAX 9000
/* the building types: the records of Data/A_Geb.dat (ai_BTypesPtr, gm_LoadTables), AIBLD.type below it */
#define AI_BUILDING_TYPES 0x58
typedef struct AIBLD { /* 0xa9 bytes, ai_Buildings[256] */
  unsigned char type;  /* 0x00, index into ai_BTypesPtr */
  int id;              /* 0x01 */
  char name[0x20]; /* 0x05 */
  unsigned short
      masterId; /* 0x25, the character id of the building's master (the AI looks its
                   buildings up by it, am.c 0x497cf0; the upgrade message goes to it) */
  unsigned short owner; /* 0x27, index into ai_Chars */
  unsigned short
      mainRoom; /* 0x29, the building's main room (scene record), as its creation chose it; the original also kept the
                   room its panel showed here, the port's own on each machine (lc.c ai_PanelRoom) */
  int saved2b; /* 0x2b, saved and loaded whole (ls_WriteBuildings); no reader read yet */
  unsigned char
      saved2f; /* 0x2f, saved and loaded (ls_WriteBuildings); no reader read yet */
  int travel30; /* 0x30, he_AllocTransport sums it over the start and the goal building into
                   HEEVENT.transportTravel (reasoned guess: a travel weight; no other reader read yet) */
  unsigned char
      side; /* 0x34, of a foreign city (kind 'G') the side of the town map it lies at,
               0 .. 7 (lc.c ai_BuildTownMap's direction table: north, then clockwise) */
  int saved35; /* 0x35, saved and loaded (ls_WriteBuildings); no reader read yet */
  int budget; /* 0x39, the money the building may spend this round: main_EndRound spreads its owner's goods value (x 75) over the buildings by AIBTYPE.level (2 / 4 / 8 shares, capped) and copies it to the AICHAR.budget of the local jobs; ai.c buys up to it */
  int wageRate; /* 0x3d, the percent of the job wages its workers get, AI_WAGE_RATE_MIN .. AI_WAGE_RATE_MAX (main_SettleRound pays wage * rate / 100; below 100 lowers their opinion of the owner, above raises it) */
  int treatment; /* 0x41, the treatment of the workers, 0 very lax .. 4 inhuman (the personnel book's list, lcdom.c
                    ai_PersonnelBook); main_SettleRound moves the workers' opinion of the owner by it: 0 / 1 raise it,
                    3 / 4 lower it */
  int storePriceRate; /* 0x45, a percent on the goods price of a kind 2 building's store (ai_BuildTradeOffers:
                         price * rate * 0.01f); 100 from the creation on, never written otherwise */
  float
      storePriceFactor; /* 0x49, the factor on the goods price of the goods taken out of the building's store: a
                           trade cart's purchase (he_RunTrade), the transport window, gm_CollectOffers (a market
                           (AIBTYPE.kind 0xa) asks 1.1 instead) */
  int roundIncome; /* 0x4d, the round's takings: the value of the goods made (cm.c), the loot, ransoms and
                       protection money brought home (he.c, cmfight.c); gm_BuildingBalance shows it (its
                       out[0x12]); cleared at every round settlement (main_SettleRound) and day end
                       (gm_EndDayIncomes) */
  int round51; /* 0x51, cleared at every round settlement (main_SettleRound), saved and loaded; no
                  reader read yet */
  int roundInterest; /* 0x55, of a bank: the interest its loans paid this round (he.c's loan event),
                        its income in gm_BuildingBalance; cleared at every round settlement */
  unsigned short
      marks; /* 0x5a, the AIBLD_FL_* marks, saved as a word; mostly tested by its low byte, AIBLD_FL_ROUND_MARKS are
                cleared at the round settlement */
  signed char
      condition; /* 0x5c, the building's condition 0 .. AI_BLD_CONDITION_MAX ("Zustand", the building window's
                    TXT_MN_GEBAEUDE_ZUSTAND + 9 - condition / 10): damage lowers it, 0 destroys the building
                    (gm_ChangeBuildingCondition), renovation below a rolled threshold raises it (am.c) */
  union { /* 0x65 .. 0x95, by the building's type (ls_WriteBuildings saves the 0x30 bytes whole for the types
             without a writer of their own; the create message (type 10, cm_ExCreateBuilding) carries them as one) */
    char kindData[0x30]; /* 0x65 */
    struct { /* the churches (gt_KIRCHE), the town guards (gt_STADTWACHE), the robbers' camps and the class 2
                forest / quarry / mine (gm_BuildingClass) */
      int earnings; /* 0x65, a guard house adds the rewards to it (he.c, field 0x65); with daySum it prices
                       the lease of a forest / quarry / mine (he_PostEvent67's message 0x67, ai_BuildingWindow's
                       sale to the town pays half of both and adds that payment to it, a field delta); a
                       church's goes into gm_BuildingBalance */
      int daySum; /* 0x69, a per-day sum: a church's goes into gm_BuildingBalance and is cleared at every
                     round start (main_BeginPlayerRound); a robbers' camp gets the loot of a robbery added
                     (he.c, field 0x69) */
      int v6d; /* 0x6d, no reader read yet */
      G15PLANTMAP_REF plantMap; /* 0x71, of the forest: its plant places (gm_PlantMaps, rd.c veg_Plants) */
    };
    struct { /* the thieves' guilds (gt_DIEBESGILDE) */
      int hostage; /* 0x65, the netId of the kidnapped character it holds, -1 none (ai_CalcMeisterDiebe
                      posts the kidnap event 0x3c only then, he_AllocKidnap cancels one otherwise; the
                      ransom window, sv_SelectPanelObject and gm_Homeless look the character up by it) */
      int loot; /* 0x69, the ransoms and the burglaries' loot of the day (he.c, field 0x69), cleared at
                   the end of the day (gm_EndDayIncomes) */
    };
    struct { /* the banks (gt_GELDLEIHE) */
      int interest; /* 0x65, the interest rate its owner sets, AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX
                       (lc.c ai_CreditReleaseWindow sets it, the port's: by the player command
                       pcmd_SetBankInterest) */
      int messengerFee; /* 0x69, the money messenger's fee in percent, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX
                           (lc.c ai_ExchangeFeesWindow sets it, the port's: by the player command pcmd_SetBankFees;
                           lc_SendMoneyMessenger takes it of the paid value) */
      int exchangeFee; /* 0x6d, the exchange fee in percent, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX (lc.c
                          ai_ExchangeWindow takes it of the exchanged value; set as messengerFee) */
    };
    struct { /* the houses (gt_WOHNUNG, gb_HAUS .. gb_PALAZZO) */
      int ownerNetId; /* 0x65, the netId of the character it was built for, -1 none (gm_CreateBuilding) */
      AITIME
      created; /* 0x69, the game time it was created (gm_CreateBuilding; mission.c's goals measure
                  its age) */
    };
    struct { /* the inns (gt_WIRTSHAUS): the round's counters of the inn simulation (he.c 0x54d260 adds
                to them per sale, he_InnReport reports and resets them) */
      int takings; /* 0x65, what the guests paid this round (the prices of the sales) */
      short guests; /* 0x69, the guests of the round */
      short
          served; /* 0x6b, the guests who bought (served / guests below 0.5: the bad report) */
      int lastTakings; /* 0x6d, the takings of the last round (he_InnReport copies them) */
    };
    struct { /* a building an auction sold (cm_ResolveAuction): its price and year; no reader is known */
      char padAuction65[4];
      int auctionPrice; /* 0x69 */
      int auctionYear;  /* 0x6d */
    };
    struct { /* the workers' lodgings (gt_PERSONALWOHNUNG) */
      unsigned char
          residents; /* 0x65, the characters whose residence it is, below the capacity of its ord kind
                        record (cm_ExSetHome) */
    };
    struct { /* the Kontor (gb_KONTOR) and the foreign cities */
      int townSlot; /* 0x65 (reguild: playerSlot), its town's slot (ai_Towns; sv_OpenBuildingPanel) */
    };
    struct { /* the graveyards (gt_FRIEDHOF) */
      GVYARD_REF yard; /* 0x65, its graveyard record (gv.h, gv_AllocGraveyard) */
    };
    struct { /* the alchemist's buildings (gt_DOMIZIL) */
      AHMREC_REF alchemist; /* 0x65, its alchemist's record (ahm_Alchemists, ahm.c ahm_Record) */
    };
  };
  AIWORKSET
  workSet; /* 0x99, the work settings a hired worker takes over into AICHAR flags1b4 ..
              target (cm_ExHire copies the 16 bytes; AICHAR.workSet) */
} AIBLD;

typedef struct AIBTYPE { /* 0x24d bytes, ai_BTypesPtr[] */
  unsigned char
      kind; /* 0x000, the building class (gm_BuildingClass; zero-extended at the reads) */
  char name
      [0x20]; /* 0x001, the type's name: its models "gb_<NAME>[_A..].ogr" (cm_ExGebUpgrade,
                 amt_ExecGebaeudeBauen), its ground plan "riss_<name>.bmp" (sv.c) */
  unsigned char
      maxRooms; /* 0x021, the most rooms a building of the type holds: the data's value plus the type's flagged
                   room objects (gm_LoadTables); lc.c ai_RoomUpgradeWindow and ai_DecideBuyRoom count the
                   built and running ones against it */
  unsigned char objCount; /* 0x022, the entries of treeObjects used (gm_LayoutTree) */
  unsigned short treeObjects
      [0x40]; /* 0x023, the type's tech tree objects, goods ids (bit 15 = present from the start: gm_CreateBuilding,
                 gm_AllocRaum; f3gm.c 0x509300) */
  unsigned short treeNeeds
      [0x40]
      [2]; /* 0x0a3, the two goods each of treeObjects needs first (gm_LayoutTree's tree) */
  unsigned char treeSkill
      [0x40]; /* 0x1a3, per tree object the skill or effect it raises (gm_BuildingSkill sums by it; 3 = AP) */
  unsigned char treeSkillValue[0x40]; /* 0x1e3, per tree object the amount it adds to that skill */
  unsigned char jobs
      [6]; /* 0x223, the six job ids of the kind, 0-terminated (f3gm.c gm_PermissionBits scans them for a job;
              he_RunHireMaster gives the hired character jobs[i]) */
  unsigned char jobWage0; /* 0x229 .. 0x22e, per job (jobs[i]) its wage factor (gm_JobWage: x 0x380); single
                             bytes, not an array: the declaration count of the units, period 64, stays as before
                             the overlays went */
  unsigned char jobWage1; /* 0x22a */
  unsigned char jobWage2; /* 0x22b */
  unsigned char jobWage3; /* 0x22c */
  unsigned char jobWage4; /* 0x22d */
  unsigned char jobWage5; /* 0x22e */
  unsigned char
      journeymanKind; /* 0x22f, the staff kind of the type's journeymen (AICHAR.staffKind, TXT_PERSONAL_MAENNLICH + it:
                         "Schmiedegeselle", the personnel book's "Geselle"); f3gm.c's worker lists take the
                         characters of this kind */
  unsigned char
      apprenticeKind; /* 0x230, the staff kind of its apprentices ("Schmiedelehrling", the personnel book's
                         "Lehrling"): a hire asks for one, and one with 4 years served (jobDays) is promoted
                         (ai_UpdateStaff, HE_BEFOERDERN) */
  /* the staff places, summed by every reader; nothing tells the two apart */
  unsigned char staffPlaces0; /* 0x231 */
  unsigned char staffPlaces1; /* 0x232 */
  unsigned char journeymanWage; /* 0x233, the wage factor of journeymanKind (gm_JobWage); also the goods value's
                                   base (gm_ObjectValue, gm_ItemPrice) */
  unsigned char apprenticeWage; /* 0x234, the wage factor of apprenticeKind (gm_JobWage) */
  unsigned char k235; /* 0x235 */
  unsigned char k236; /* 0x236 */
  unsigned char k237; /* 0x237 */
  unsigned char k238; /* 0x238 */
  unsigned char k239; /* 0x239 */
  unsigned char k23a; /* 0x23a */
  unsigned char k23b; /* 0x23b */
  unsigned char k23c; /* 0x23c */
  unsigned char
      storeCap0; /* 0x23d, the store's first capacity: of its object 0x2a cap[0], of 0x116 too (at least 2 / 6;
                    f3gmt.c gm_AllocRaum, gm_SetCapacities) */
  unsigned char storeCap1; /* 0x23e, the store's second capacity (cap[1]) */
  unsigned char
      generalStoreCap; /* 0x23f, the general store's (0x116) one capacity (cap[0]) when storeCap0 and storeCap1
                          are 0 */
  unsigned char storeLevel0Max; /* 0x240, the highest first slot level of the store (lvl1c; he_RunSlotOrder) */
  unsigned char storeLevel1Max; /* 0x241, the highest second slot level (lvl1d) */
  unsigned char
      generalStoreLevelMax; /* 0x242, the limit of both slot levels for an object of type 0x116 (he_RunSlotOrder) */
  int buildDays; /* 0x243, the build time in days (the tooltip ai_OpenBuildingTooltip, text 0x29; he_b.c's
                    construction and upgrade times) */
  unsigned char
      level; /* 0x247, the type's level 1 .. 3 (am.h AIBTYPEX: a count (level)); main_EndRound weighs a building's budget share 2 / 4 / 8 by it */
  unsigned char
      maxLevel; /* 0x248, the highest level of the type's line (reasoned: ai_DecideUpgradeGuild builds the next type only while level is below it) */
  int baseValue; /* 0x249, the type's own value, x 0xf00 the base of gm_EquipmentValue (reasoned: the
                    worth before the equipment) */
} AIBTYPE;
#pragma pack(pop)

/* the bit of gm_PermissionBits that lets a character work a building: its production contacts and the reserve of
   its store's goods (lc.c ai_UpdateProdGoodsList, ai_UpdateStoreGoods); the owner has it in some classes, in others
   only with a job of the building's type (AIBTYPE.jobs), in the town hall, the wells, the workers' lodgings and the
   guild houses an office holder */
#define GM_PERM_WORK 0x200

/* The production settings chain (lcmap.c, 0x6f26c0, the head ai_Settings): one 0x4c-byte record per building of a
   human, the master's weights of its goods. The seed at +4, the rotation byte at +8, seven {good, weight, lock} slots
   at +0xc (stride 8) and the factor at +0x44 */
#define AI_SETTING_SLOTS 7
/* the weights of a setting's used slots sum to it (lcmap.c ai_FillSettingWeights), a slot's weight lies within it */
#define AI_SETTING_WEIGHT_TOTAL 100
/* the weight factor of a production setting in percent (AIPRODSETTINGTAIL.factor * 100): the master letter's slider
   (lcamt.c ai_ShowWorkSettingsPage) */
#define AI_SETTING_FACTOR_MIN 0x32
#define AI_SETTING_FACTOR_MAX 0x96
typedef struct AIPRODSLOT { /* one slot of a setting (stride 8) */
  int good;             /* +0x00, the good id of the slot */
  unsigned char
      weight; /* +0x04, the slot's weight in percent (ai_FillSettingWeights sums the seven to 100) */
  unsigned char
      lock; /* +0x05, 1 when the row is locked (ai_MasterLetterSettings toggles it) */
  char pad06[2];
} AIPRODSLOT;
typedef struct
    AIPRODSETTING { /* 0x4c bytes, a production setting record (the next at +0x48) */
  int bldId; /* +0x00, the id of the building it is for (AIBLD.id; the chain's key, ai_FindSetting /
                ai_FindSettingSlots) */
  int seed;  /* +0x04, the LCG state of the record's random */
  unsigned char
      rotate; /* +0x08, the rotation index ai_SetSettingWeight advances */
  char pad09[3];
  AIPRODSLOT slots[AI_SETTING_SLOTS]; /* +0x0c, the good slots (ai_FindSettingSlots returns this table) */
  float
      factor; /* +0x44, the weight factor (1.0f at creation, ai_SettingFactor) */
  struct AIPRODSETTING *
      next; /* +0x48, the next setting of the chain (ai_FreeSettingChain frees it first) */
} AIPRODSETTING;
typedef struct
    AIPRODSETTINGTAIL { /* the tail a setting's slot table points at: the seven slots, then the factor */
  AIPRODSLOT slots[AI_SETTING_SLOTS];
  float
      factor; /* +0x38 of the table (= +0x44 of the record), ai_SettingFactor */
} AIPRODSETTINGTAIL;
extern AIPRODSETTING *
    ai_Settings; /* 0x6f26c0, the head of the production settings chain, 0: none */
#define AI_MAX_BUILDINGS 256
extern AIBLD ai_Buildings[AI_MAX_BUILDINGS]; /* the buildings */
/* the head of each building's object list (gm_Query, gm_RemoveObject), by its place in ai_Buildings: kept beside the
   World's records as it is a pointer */
extern struct AIOBJ *ai_BuildingObjects[AI_MAX_BUILDINGS];
#define AI_BLD_OBJECTS(b) (ai_BuildingObjects[(b) - ai_Buildings])
/* what each machine keeps of a building for its own player and its scene, by its place in ai_Buildings; natural
   layout wherever it is included (cm_types.h is read under pack(1)) */
#pragma pack(push, 8)
typedef struct AIBLDVIEW {
  struct D3OBJECT *object; /* its 3D object in the scene */
  int smokeEffect;         /* the id of the running chimney smoke effect (evt_FindById), -1 none */
  signed char prodScroll;  /* the production window's scroll position in rows (lc.c ai_ProductionWindow) */
  ORDCREDIT credits[3];    /* a bank's credit offers for this machine's player (gm_GetCreditOffers) */
} AIBLDVIEW;
#pragma pack(pop)
extern AIBLDVIEW ai_BuildingViews[AI_MAX_BUILDINGS];
#define AI_BLD_VIEW(b) (&ai_BuildingViews[(b) - ai_Buildings])
#endif
