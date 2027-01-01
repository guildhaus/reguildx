/* what gm_CollectCarried collects for a person, for the units that read it (f3gmt.c, main.c) */
#ifndef F3GM_CARRY_H
#define F3GM_CARRY_H
#pragma pack(push, 1)
/* what gm_CollectCarried collects for a person (main.c's round change reads the goods and the capacity). The
   original's also listed the person's carried-goods records (0x100 at 0x74e1e0), which nothing in its exe filled */
typedef struct GMCARRY {
  int units; /* 0x000, the 0xe-byte units */
  struct {
    unsigned char
        good; /* a good (its name is the text 0x253 + good), 0 ends the list */
    int amount;
  } goods
      [9]; /* 0x004, what the round change lists on the balance page (main.c 0x5384e0) */
  int capacity; /* 0x031, the free capacity (unaligned) */
} GMCARRY;
#pragma pack(pop)
#endif
