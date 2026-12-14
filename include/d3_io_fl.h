struct D3VECTOR4;
struct VFSFILE;
/* d3_io_fl.h -- d3_io_fl: the fast-chunk BGF loader, mesh helpers and fast-chunk writer
   (0x450860..0x451e7c), see d3_io_fl.c.
   d3_FindBGF and d3_CalcNormals are declared in d3_io_t.h. Names are ours. */
#ifndef UNK_450860_H
#define UNK_450860_H
#include "d3_io_t.h" /* D3BGF / D3BGFMAT */
#include "d3.h"      /* the D3 records and typedefs this header names */

struct VFSFILE *
d3_OpenFastChunk(char *path); /* 0x4507a0, opens the fast chunk file */
void d3_CalcBounds(D3BGF *m); /* 0x450ec0 */
int d3_FLChunkSize(D3BGF *m, D3BGFDESC *d); /* 0x451180 */

/* 0x451250 d3_AddFLChunk (was unk_451250.h, worker mesh) */

/* D3_ZERO (d3.h) */
#define D3FL_ZERO_AT(var, size) { memset((void *)(var), 0, (size)); }

/* D3_COPY (d3.h) */
#define D3FL_COPY(dst, src, size) { memcpy((dst), (void *)(src), (size)); }

/* the same (D3E_COPY3 in d3_engine.h) */
#define D3FL_COPY3(dst, src, size) { memcpy((dst), (src), (size)); }

/* declared in other units' headers before (moved to the owner) */
void d3_AddFLChunk(char *path, char weld); /* 0x451250 */
void d3_CalcNormals(D3BGF *m);             /* 0x450dc0 */
D3BGF *d3_FindBGF(char *path, char *name, char *texnames, int ntexsets,
                  int ntex); /* 0x450860 */

#endif
