/* Declarations of unk_4adf40.c (0x4adf40..). Names are ours. */
#ifndef UNK_4ADF40_H
#define UNK_4ADF40_H

#include "am.h"

#include "hst_types.h"      /* HSTLIST */
extern HSTLIST hst_Lists[4]; /* 0xf83540 */
/* the KOMMENTARE command's key list in the history texts (ai_CommandComments; the save keeps the next entry) */
extern int hst_KeyFirst; /* 0x601064 */
extern int hst_KeyLast;  /* 0x601068 */
extern int hst_KeyNext;  /* 0x60106c */

void ai_SplitTokenFormat(char *src, char *dst, int *n1, int *n2); /* 0x4adf40 */
int ai_NotInLists(int id);                                        /* 0x4adfb0 */
int ai_IsLivingCharacter(unsigned short id);                      /* 0x4adff0 */
int ai_IsLivingPlayer(unsigned short id);                         /* 0x4ae030 */
int ai_IsLivingNonPlayer(unsigned short id);                      /* 0x4ae080 */
int ai_IsLivingHuman(unsigned short id);                          /* 0x4ae0d0 */
int ai_IsLivingInhabitant(unsigned short id);                     /* 0x4ae120 */
int ai_TokenMayor(int mode, HSTLIST *row, int k, char *fmt,
                  char *out); /* 0x4ae160 */
int ai_TokenBishop(int mode, HSTLIST *row, int k, char *fmt,
                   char *out); /* 0x4ae280 */
int ai_TokenRandomGuildMaster(int mode, HSTLIST *row, int k, char *fmt,
                              char *out); /* 0x4ae3a0 */
int ai_TokenRandomOfficeHolderFemale(int mode, HSTLIST *row, int k, char *fmt,
                                     char *out); /* 0x4ae600 */
int ai_TokenRandomOfficeHolder(int mode, HSTLIST *row, int k, char *fmt,
                               char *out); /* 0x4ae900 */
int ai_TokenRandomOfficePerson(int mode, HSTLIST *row, int k, char *fmt,
                               char *out); /* 0x4aec00 */
int ai_TokenRichestInhabitant(int mode, HSTLIST *row, int k, char *fmt,
                              char *out); /* 0x4aef10 */
int ai_TokenBestInn(int mode, HSTLIST *row, int k, char *fmt,
                    char *out); /* 0x4af090 */
int ai_TokenMoney(int mode, HSTLIST *row, int k, char *fmt,
                  char *out); /* 0x4af1b0 */
int ai_TokenCityTreasury(int mode, HSTLIST *row, int k, char *fmt,
                         char *out); /* 0x4af2c0 */
int ai_TokenRandomChurchProfession(int mode, HSTLIST *row, int k, char *fmt,
                                   char *out); /* 0x4af3f0 */
int ai_TokenRandomRich(int mode, HSTLIST *row, int k, char *fmt,
                       char *out); /* 0x4af6c0 */
int ai_TokenRandomNpcInhabitant(int mode, HSTLIST *row, int k, char *fmt,
                                char *out); /* 0x4af8d0 */
int ai_TokenRandomMerchant(int mode, HSTLIST *row, int k, char *fmt,
                           char *out); /* 0x4afa20 */
int ai_TokenRandomPlayer(int mode, HSTLIST *row, int k, char *fmt,
                         char *out);                          /* 0x4afc30 */
int ai_CommandFest(HSTLIST *row, int slot, char *fmt);         /* 0x4afdd0 */
int ai_CommandSiegeStart(HSTLIST *row, int slot, char *fmt);   /* 0x4afe80 */
int ai_CommandUprising(HSTLIST *row, int slot, char *fmt);     /* 0x4aff30 */
int ai_CommandFire(HSTLIST *row, int slot, char *fmt);         /* 0x4affc0 */
int ai_CommandTornado(HSTLIST *row, int slot, char *fmt);      /* 0x4b0050 */
int ai_CommandCityTreasury(HSTLIST *row, int slot, char *fmt); /* 0x4b00e0 */
int ai_CommandWealthTax(HSTLIST *row, int slot, char *fmt);    /* 0x4b02a0 */
int ai_CommandWealth(HSTLIST *row, int k, char *fmt);          /* 0x4b0360 */
int ai_CommandOfficeStanding(HSTLIST *row, int k, char *fmt);  /* 0x4b04a0 */
int ai_CommandKillPlayer(HSTLIST *row, int k, char *fmt);      /* 0x4b05e0 */
int ai_CommandExecution(HSTLIST *row, int k, char *fmt);       /* 0x4b0640 */
int ai_CommandPrison(HSTLIST *row, int k, char *fmt);          /* 0x4b08e0 */
int ai_CommandOfficeInventoryPlus(HSTLIST *row, int slot,
                                  char *fmt);                    /* 0x4b0950 */
int ai_CommandLaw(HSTLIST *row, int slot, char *fmt);             /* 0x4b09f0 */
int ai_CommandLawChange(HSTLIST *row, int slot, char *fmt);       /* 0x4b0b50 */
int ai_CommandFaithChange(HSTLIST *row, int slot, char *fmt);     /* 0x4b0d40 */
int ai_CommandRiot(HSTLIST *row, int slot, char *fmt);            /* 0x4b0fd0 */
int ai_CommandBreakGuildSeats(HSTLIST *row, int slot, char *fmt); /* 0x4b1060 */
int ai_CommandViewDonation(HSTLIST *row, int slot, char *fmt);    /* 0x4b1880 */
int ai_CommandParticipation(HSTLIST *row, int slot, char *fmt);   /* 0x4b1950 */
int ai_CommandRemoteTradeRaider(HSTLIST *row, int slot, char *fmt);
int ai_CommandPlague(HSTLIST *row, int slot, char *fmt);
void hst_ResetLists(void);                                       /* 0x4b1f30 */

/* declared in other units' headers before (moved to the owner) */
void hst_YearlyHistory(int cmd); /* 0x4b3960, the yearly history */
void hst_LoadPlayerTexts(void);  /* 0x4b1d20, loads the player texts */
void hst_ResetPlayerTexts(void); /* 0x4b1e40, resets the player texts */
void hst_SetTextsOn(
    unsigned char on); /* 0x4b1f90, switches the player texts on / off */

#endif
