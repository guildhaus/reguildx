/* The virtual file system ("vfs_Tfopen", "vfs:fseek(...)" strings), implemented in Zig: src/zig/vfs.zig.
   Files are looked up in a directory tree that covers the real directories and the contents of zip archives
   (*.bin5 .. *.bin0, *.bin); an open file reads from a plain FILE, a gzip file, a file inside a zip, or a
   memory buffer (raw or deflated). The types are opaque: vfs_DirCount / vfs_DirName list a directory. */
#ifndef UNK_430130_H
#define UNK_430130_H

#include <stdio.h>

typedef struct VFSFILE VFSFILE;   /* an open file */
typedef struct VFSDIR VFSDIR;     /* a directory of the tree */
typedef struct VFSENTRY VFSENTRY; /* a file of the tree */

extern VFSDIR *vfs_Root; /* 0x6333fc, the root of the tree (named with the root's upper-cased path) */

void err_Message(char *msg);          /* 0x4222b0 */
void *mem_Alloc(int size, char *tag); /* 0x4223c0 */
void mem_Free(void *p);               /* 0x422620 */

void vfs_ToSlashes(char *path);                           /* 0x42ed10, '\\' -> '/' */
struct VFSDIR *vfs_FindDir(char *path, struct VFSDIR *d); /* 0x42f7e0 */
struct VFSENTRY *vfs_FindFile(char *path, struct VFSDIR *d,
                              struct VFSDIR **found);      /* 0x42f8f0 */
char *vfs_DirPath(VFSDIR *d, VFSDIR *stop, char *out); /* 0x42fbf0 */
char *vfs_GetPath(char *name, struct VFSDIR *d, struct VFSDIR *stop,
                  char *out);                                   /* 0x42fca0 */
VFSFILE *vfs_Tfopen(char *name, char *mode, VFSDIR *dir);       /* 0x430470 */
int vfs_fclose(VFSFILE *f);                                     /* 0x430aa0 */
unsigned int vfs_fread(void *buf, int size, int n, VFSFILE *f); /* 0x430bd0 */
char *vfs_fgets(char *buf, int n, VFSFILE *f);                  /* 0x430dc0 */
unsigned vfs_fwrite(
    const void *buf, int size, int n,
    struct VFSFILE *
        f); /* 0x430e30, writes n items of size bytes to the file (the save game writer) */
int vfs_fseek(struct VFSFILE *f, long offset, int origin); /* 0x430fa0 */
long vfs_ftell(VFSFILE *f);                                /* 0x431170 */
/* the port's: size bytes of data as a gzip image in a malloc'd buffer of *out bytes, 0 without memory */
unsigned char *vfs_Gzip(const unsigned char *data, unsigned int size, unsigned int *out);
VFSFILE *vfs_MemOpen(unsigned char *buf, unsigned int size,
                     char *mode);    /* 0x4311d0 */
char vfs_Init(char *root, char unk); /* 0x431490 */
char vfs_InitBase(char *root, char *base, char unk); /* ours: vfs_Init with a base below the root (vfs.zig) */
void vfs_Exit(char warn);            /* 0x431510 */

/* Ours (the original's callers read the directory's fields): the number of files of d, and the name of
   file i (0 <= i < vfs_DirCount), in name order. */
int vfs_DirCount(VFSDIR *d);
const char *vfs_DirName(VFSDIR *d, int i);

#endif
