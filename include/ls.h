/* Declarations of ls.c, the save game unit from 0x519010 (load / save, the network game transfer):
   its functions and data as the definitions spell them. Names are ours except the ls_* ones the
   strings leak. */
#ifndef LS_H
#define LS_H
struct VFSFILE;

#include "ls_types.h" /* NETHDR, LSSAVE */

struct CHACTION;

int ls_LanguageOf(char *s);                                /* 0x519010 */
int ls_GetLanguage(void);                                  /* 0x5190a0 */
int ls_SaveGame(char *name, char *path, unsigned flags);   /* 0x5190b0 */
/* the port's: ls_SaveGame into the open file f, which the caller closes; 0 on a failed write */
int ls_SaveGameTo(struct VFSFILE *f, char *path, unsigned flags);
/* the port's: the length of a save's shared part, its bytes before the local trailer (docs/saves.md) */
unsigned int ls_SharedSize(const unsigned char *data, unsigned int size);
int ls_WriteSaveHeader(struct VFSFILE *f, unsigned flags); /* 0x5194c0 */
void ls_RefsToIds(void);                                   /* 0x519a00 */
void ls_IdsToRefs(void);                                   /* 0x519aa0 */
int ls_RelinkScene(struct VFSFILE *f);                     /* 0x519b50 */
int ls_WriteBuildings(struct VFSFILE *f);                  /* 0x519d20 */
int ls_WriteCharacters(struct VFSFILE *f);                 /* 0x51a4b0 */
int ls_WritePlayerSlots(struct VFSFILE *f);                     /* 0x51b340 */
int ls_WriteAvatars(void *f);                                   /* 0x51bdb0 */
int ls_WriteEventTables(struct VFSFILE *f);                     /* 0x51bdc0 */
int ls_WriteHistory(struct VFSFILE *f);                         /* 0x51c450 */
int ls_WriteMessageQueues(struct VFSFILE *f);                   /* 0x51c560 */
int ls_WriteEnvironment(struct VFSFILE *f);                     /* 0x51c870 */
int ls_Read(void *buf, int size, int count, struct VFSFILE *f); /* 0x51c920 */
/* the port's: the World's globals names (C names, separated by spaces), each a block of the save's walk
   (src/zig/sim/save_c.zig, docs/saves.md), written to f or read from it; 1, 0 when a write or a read fails or a
   block is not laid out as this build's global */
int world_SaveTables(struct VFSFILE *f, const char *names);
int world_LoadTables(struct VFSFILE *f, const char *names);
/* the global name as one block, each record's copy changed by fix(record, index) before it is written */
int world_SaveTableFixed(struct VFSFILE *f, const char *name, void (*fix)(void *rec, int i));
int ls_LoadGame(char *name); /* 0x51c950 */
int ls_LoadCity(char *name); /* ls_LoadGame of a new game's city file, which may be of an earlier version */
/* the port's: ls_LoadGame of a save game in memory (a replay's recorded save, netrec.h) */
int ls_LoadGameMemory(unsigned char *data, unsigned int size);
/* the port's: a network game loaded from the host's save (data, size bytes) with the local trailer of this machine's
   own copy, the save own (docs/saves.md): its player and view; 0 when own has none */
int ls_LoadNetworkGame(unsigned char *data, unsigned int size, char *own);
/* the port's: the header of this machine's save name with its own view (the local trailer) in hd; its player's
   character, -1 when the save has no trailer or cannot be read */
int ls_ReadOwnSave(char *name, LSHDR *hd);
/* the port's snapshot (docs/saves.md): the game saved into memory as this machine's save, at a message point; a
   malloc'd buffer of *size bytes, 0 when it cannot be written */
unsigned char *ls_SnapshotWrite(unsigned int *size);
/* the snapshot data (size bytes) loaded over the running game, whose session goes on: its message queues kept; 0
   when it cannot be loaded or a view is open (sv.h sv_ViewsClosed) */
int ls_SnapshotLoad(unsigned char *data, unsigned int size);
/* SNAPSHOTTEST=<n> on the command line: at the end of every n-th game minute's steps (cm.c cm_ExTime, where a
   network save is written; a minute with a fight or a view open, sv.h sv_ViewsClosed, waits for the next
   without) the game writes its snapshot and loads it in place, and traces whether the netsum state after the load
   is the state before ("snapshot: ...") */
void ls_SnapshotConfigure(const char *cmd);
/* the resync's (desync.h): the host's snapshot sent in blocks as the start's game (ls_SendGame), 0 without memory;
   and loaded over the running game as ls_SnapshotLoad does, with this machine's own view (its local trailer, as
   ls_LoadNetworkGame), 0 when it cannot be loaded or a view is open */
int ls_ResyncSend(const unsigned char *data, unsigned int size);
int ls_ResyncLoad(unsigned char *data, unsigned int size);
void ls_SnapshotMinute(void);
int ls_ReadSaveHeader(struct VFSFILE *f, LSHDR *h);    /* 0x51cee0 */
int ls_LoadScene(struct VFSFILE *f);                   /* 0x51d2d0 */
int ls_ReadObjects(struct VFSFILE *f);                 /* 0x51d3d0 */
void ls_HookBuildingCB(struct D3OBJECT *o);            /* 0x51d4f0 */
void ls_ClearObjectFlag(struct D3OBJECT *o);           /* 0x51d530 */
int ls_ReadBuildings(struct VFSFILE *f);               /* 0x51d550 */
int ls_ReadPlayerRecords(struct VFSFILE *f);           /* 0x51db00 */
int ls_ReadCharacters(struct VFSFILE *f);              /* 0x51de70 */
int ls_ReadPlayerSlots(struct VFSFILE *f);             /* 0x51f080 */
int ls_ReadAvatars(void *f);                           /* 0x51fb80 */
int ls_ReadEventTables(struct VFSFILE *f);             /* 0x51fb90 */
int ls_ReadHistory(struct VFSFILE *f);                 /* 0x520200 */
int ls_ReadMessageQueues(struct VFSFILE *f);           /* 0x520310 */
int ls_ReadEnvironment(struct VFSFILE *f);             /* 0x5205f0 */
int ls_FixupAfterLoad(void);                           /* 0x5206b0 */
int ls_SendGame(char *name);                           /* 0x520a30 */
int ls_ReceiveGame(void);                              /* 0x520b80 */
/* the port's: waits until the game the host uploads is in cm_LoadBuf (cm_dwLoadSize bytes) */
void ls_AwaitGame(void);

#ifndef DATA_VIEWS_H
#endif
extern LSSAVE ls_stPathSave;                   /* 0x75e640 */
extern unsigned short ai_ScrImage_arr[19200]; /* 0x766320 */
extern LSHDR
    ls_LoadedHeader; /* 0x76f920, the header of the loaded save game (ls_LoadGame) */
extern int ls_Language;                     /* 0x62364c */
extern int ls_Version;                      /* 0x623650 */
/* the port's save version: the original's 0x1005a with each action's fields written by its type, the characters'
   flags in four words by kind and the characters' layout of the Zig record (docs/saves.md) */
#define LS_VERSION 0x10076
/* the versions of the original's city files that a new game reads (ls_LoadCity, ls_ReceiveGame): the install's are
   0x10053 (Tutorial) and 0x10056, the original wrote 0x1005a */
#define LS_CITY_OLDEST 0x10053
#define LS_CITY_NEWEST 0x1005a
extern const char ls_LanguageNames[][0x40]; /* 0x5ee978 */
extern struct D3FLMAP
    *d3_Terrain;           /* 0x633738, d3_fl.c: the current terrain map */
extern int ls_SpareInt;    /* 0x6f1bcc */
extern unsigned char ls_SaveSlot; /* 0x6f1c38 */
extern int he_EventTop;   /* 0x6f261c, the highest used index of he_Evts */
extern int he_QuickTop;   /* 0x6f2620 */
extern int he_EventCnt; /* 0x7585e4 */
#ifndef DATA_VIEWS_H
#endif
extern unsigned cm_dwLoadSize;     /* 0xa68d28 */
extern int cm_TailSeqNo;           /* 0xf81168 */
extern unsigned cm_LoadReceived; /* 0xf81220 */

#endif
