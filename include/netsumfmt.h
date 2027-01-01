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
/* NS_T_FIGHT only on the machines of a fight: not in the total (netsum.zig Table.inTotal); NS_T_EVT the events of the
   kinds that are not shared, NS_T_ERRAND the AI's errands (he_errand.h, shared kinds) and NS_T_SEVT the other shared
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
  NS_T_PLANT,
  NS_T_ALCH,
  NS_T_ROUTE,
  NS_TABLES
};

/* a new game minute: its line start ("year <y> <hh>:<mm>"), the sums started */
void ns_MinuteStart(int year, unsigned int hour, int min);
/* entry i of table t, in use, into the minute's sums */
void ns_SumRow(int t, int i, NSROW *r);
/* entry i of table t, which only this machine has by design (a news box): into loc only */
void ns_SumLocal(int t, int i, NSROW *r);
/* the minute's total: the hash of the parts every machine must agree on */
unsigned long long ns_Total(void);
/* the minute's summary line, into the minute's lines; rnd and srnd the two generators' states */
void ns_WriteSummary(unsigned int rnd, unsigned int srnd);
/* the detail's previous values of table t's count entries; 0 without the memory */
int ns_DetailInit(int t, int count);
/* the detail line for the entry at place i of table t, named key (its index, an event's id), into the minute's
   lines; r 0: the place holds none. In a key minute also all its fields (ns_KeyMinute) */
void ns_WriteDetail(int t, int i, int key, NSROW *r);
/* the game's end: the detail's previous values and the ring's minutes dropped, for the next game in the process */
void ns_DetailReset(void);
/* the ring of the last minutes' lines (netsum_c.zig): on for this game, from the next minute on */
void ns_RingOn(int on);
/* nonzero when the minute being written is a key minute of the ring */
int ns_KeyMinute(void);
/* a note line ("# text"): to log when it is open (0: none), and to the ring's newest minute */
void ns_Note(FILE *log, const char *text);
/* the minute's end: its lines to the files open (0: none) and into the ring */
void ns_MinuteEnd(FILE *log, FILE *detail);
/* a snapshot at another point than a minute's, named by the clock's minute: the minute's sums and lines kept aside,
   every field of every entry into the detail lines; ns_SnapshotEnd writes them to log and detail and gives the
   minute's back */
void ns_SnapshotBegin(int year, unsigned int hour, int min);
void ns_SnapshotEnd(FILE *log, FILE *detail);
/* ns_SnapshotEnd with the summary line into line (at most size bytes) and no detail lines */
void ns_SnapshotEndLine(char *line, int size);
/* the points inside a minute (netsum.h STEPSUM=): their own previous values of table t's count entries (0 without
   the memory); a point begun as a snapshot, its lines named "year <y> <hh>:<mm>.<point>" with the changes since the
   point before; ns_PointEnd writes them to log and detail and gives the minute's back */
int ns_PointInit(int t, int count);
void ns_PointBegin(int year, unsigned int hour, int min, unsigned int point);
void ns_PointEnd(FILE *log, FILE *detail);
/* the ring's minutes from its oldest key minute on: head and the summary lines to the file log, the detail lines to
   the file detail; the minutes written, 0 for none */
int ns_RingDump(const char *head, const char *log, const char *detail);
/* the memory the ring's minutes hold, in bytes */
unsigned int ns_RingBytes(void);
/* the tick ring (netsum_c.zig): a sim step's town bodies, kept with the ring of minutes (netsum.h netsum_Tick). A
   step begins (step: the game's steps from its start or its load), its bodies in the step's order (name: the
   body's D3OBJECT name, chr its ai_Chars index or -1, v its place and angles x y z, rotation x y z), its end */
void ns_TickBegin(unsigned int step, int year, unsigned int hour, int min);
void ns_TickBody(const char *name, int chr, const float v[6]);
void ns_TickEnd(void);
/* the ring's ticks from the minute two before the given one on to the file path, after the header line head; the
   ticks written, 0 for none */
int ns_TickDump(const char *path, const char *head, int year, int hour, int min);
/* the memory the tick ring holds, in bytes */
unsigned int ns_TickBytes(void);
/* entry i of table t from its World record (src/zig/world/), walked from the record's type: 1, 0 when t holds no World
   records or the record is not in use */
int ns_WorldRow(int t, int i, NSROW *r);
/* the World record's row of entry i of table t beside old, the row C put together for it: the first value where they
   part traced ("netsum compare: ..."), nothing for a table of no World records */
void ns_WorldCompare(int t, int i, NSROW *old);
/* the fields of the event record in slot of he_Evts into r, walked from its type */
void ns_EventFields(NSROW *r, int slot);
/* the fields of the action a (CHACTION, of either pool) into r, walked from its type, by their names after "act." */
void ns_ActionFields(NSROW *r, const void *a);
/* the fields of the character record c (AICHAR) into r, walked from its type */
void ns_CharFields(NSROW *r, const void *c);
/* reads the NETSUM flags of the command line: 0 when it has none, else 1, *detail NETSUMDETAIL, and the prefix
   copied to prefix (size bytes) when it has one that fits */
int ns_Command(const char *cmd, int *detail, char *prefix, int size);

#endif
