/* The checksum log's rows, hashes and format (src/zig/netsum.zig, the port's; its C layer src/zig/netsum_c.zig) for
   src/netsum.c, which reads the game's state into the row (include/netsum.h has the log's use and format). One row,
   one minute's sums and the detail file's previous values, the game thread's. */
#ifndef NETSUMFMT_H
#define NETSUMFMT_H

#include <stdio.h>

/* an entry's flat row of named 32-bit values (floats by their bits, a text by its hash); the names and texts are
   kept as pointers, valid while the row is in use */
typedef struct NSROW NSROW;

/* the row, emptied (one row: in use until the next call) */
NSROW *ns_RowStart(void);
/* the values put from now on are local (on != 0: may differ between machines by design, hashed into loc, not the
   total) or shared */
void ns_Local(NSROW *r, int on);
void ns_Int(NSROW *r, const char *name, int v);
void ns_Uint(NSROW *r, const char *name, unsigned int v);
void ns_Hex(NSROW *r, const char *name, unsigned int v);
/* a float by its bits; index -1 for a scalar, else an array element */
void ns_Float(NSROW *r, const char *name, int index, float f);
void ns_Ints(NSROW *r, const char *name, const int *a, int n);
/* n elements of an array from its element first on (named name[first] ..) */
void ns_IntsAt(NSROW *r, const char *name, int first, const int *a, int n);
void ns_Bytes(NSROW *r, const char *name, const unsigned char *a, int n);
void ns_Floats(NSROW *r, const char *name, const float *a, int n);
/* a text field of at most n bytes (to its terminating 0) */
void ns_Str(NSROW *r, const char *name, const char *s, int n);

#define NS_FNV64_BASIS 0xcbf29ce484222325ull
/* 32-bit FNV-1a of n bytes */
unsigned int ns_Fnv32(const void *p, int n);
/* 64-bit FNV-1a, one 32-bit value (its 4 bytes, low first) */
unsigned long long ns_Mix(unsigned long long h, unsigned int v);

/* the tables, in the summary line's order (netsum.zig Table) */
/* NS_T_FIGHT only on the machines of a fight, NS_T_EVT not alike: not in the total (netsum.zig Table.inTotal);
   NS_T_ERRAND the AI's errands (he_errand.h, a business's of a shared kind too) and NS_T_SEVT the other shared
   kinds' events (he.h he_KindShared), in it */
enum {
  NS_T_TIME,
  NS_T_CHARS,
  NS_T_BLD,
  NS_T_OBJ,
  NS_T_OFF,
  NS_T_PLR,
  NS_T_GLOB,
  NS_T_POS,
  NS_T_PARTY,
  NS_T_EVT,
  NS_T_ERRAND,
  NS_T_SEVT,
  NS_T_MKT,
  NS_T_FIGHT,
  NS_TABLES
};

/* a new game minute: its line start ("year <y> <hh>:<mm>"), the sums started */
void ns_MinuteStart(int year, unsigned int hour, int min);
/* entry i of table t, in use, into the minute's sums */
void ns_SumRow(int t, int i, NSROW *r);
/* entry i of table t, which only this machine has by design (a one-machine event): into loc only, counted apart */
void ns_SumLocal(int t, int i, NSROW *r);
/* the minute's total: the hash of the parts every machine must agree on */
unsigned long long ns_Total(void);
/* the minute's summary line to f; rnd and srnd the two generators' states */
void ns_WriteSummary(FILE *f, unsigned int rnd, unsigned int srnd);
/* the detail file's previous values of table t's count entries; 0 without the memory */
int ns_DetailInit(int t, int count);
/* the detail file's line for the entry at place i of table t to f, named key (its index, an event's id); r 0: the
   place holds none */
void ns_WriteDetail(FILE *f, int t, int i, int key, NSROW *r);
/* reads the NETSUM flags of the command line: 0 when it has none, else 1, *detail NETSUMDETAIL, and the prefix
   copied to prefix (size bytes) when it has one that fits */
int ns_Command(const char *cmd, int *detail, char *prefix, int size);

#endif
