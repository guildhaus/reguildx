/* zio: the compression the game uses, behind one interface (its only caller is vfs.c). Three parts:
   gzip files (saves; every other disk file passes through unchanged), zip archives (Resources/*.bin) and
   an in-memory inflate stream (a save received over the network). The implementation behind it can be
   swapped as a whole; tests/zio_test.zig checks what the game relies on.
   zio opens no files: the caller opens them (paths, their code page and the C runtime stay with it) and
   hands zio a ZIOIO over each. Closing a zio object does not close the file under it. */

#ifndef ZIO_H
#define ZIO_H

typedef struct ZIOGZ ZIOGZ;   /* an open gzip file */
typedef struct ZIOZIP ZIOZIP; /* an open zip archive, with a current entry */
typedef struct ZIOMEM ZIOMEM; /* an inflate stream over a memory buffer */

/* What zio needs of a file, called with the ctx given to zio_GzOpen / zio_ZipOpen. The table must stay until
   the zio object is closed (a static one does). */
typedef struct ZIOIO {
  /* Reads up to len bytes at offset: how many, 0 at the end, -1 on an error. */
  int (*read_at)(void *ctx, unsigned long offset, void *buf, unsigned int len);
  /* Appends all len bytes: 0, nonzero on an error. Only for a gzip file written (may be 0 otherwise). */
  int (*write)(void *ctx, const void *buf, unsigned int len);
  /* The file's size, -1 on an error. Only for a zip archive (may be 0 otherwise). */
  long (*size)(void *ctx);
} ZIOIO;

/* ---- gzip files ---------------------------------------------------------------------------------------- */

/* A gzip file over io/ctx: read (writing 0) or written (nonzero, from the file's start). A file read that is
   not gzip is read as it is. 0 when out of memory or the file cannot be read or written. */
ZIOGZ *zio_GzOpen(const ZIOIO *io, void *ctx, int writing);
/* Reads up to len uncompressed bytes: how many, 0 at the end, -1 on a data or read error (and after it). */
int zio_GzRead(ZIOGZ *gz, void *buf, unsigned int len);
/* Compresses len bytes into the file: how many were taken. */
int zio_GzWrite(ZIOGZ *gz, const void *buf, unsigned int len);
/* Moves to an uncompressed position, origin SEEK_SET or SEEK_CUR (not SEEK_END). Reading: anywhere (a
   backward seek starts over); writing: only forward (zeros are written). The new position, -1 on failure. */
long zio_GzSeek(ZIOGZ *gz, long offset, int origin);
/* The uncompressed position. */
long zio_GzTell(ZIOGZ *gz);
/* Ends the gzip file (a written one gets its trailer; the caller still closes the file): 0, or nonzero on an
   error. */
int zio_GzClose(ZIOGZ *gz);

/* ---- zip archives -------------------------------------------------------------------------------------- */

/* A zip archive over io/ctx; its first entry is current. 0 when it cannot be read or is not a zip. */
ZIOZIP *zio_ZipOpen(const ZIOIO *io, void *ctx);
/* The current entry: its name (cut to namesize, terminated), uncompressed size and DOS date/time. 0, or
   nonzero on an error. */
int zio_ZipEntry(ZIOZIP *zip, char *name, unsigned int namesize, unsigned long *size, unsigned long *date);
/* Makes the next entry current: 0, nonzero after the last one. */
int zio_ZipNext(ZIOZIP *zip);
/* The current entry's position, for zio_ZipSetPos (vfs keeps it per file). Not while an entry is open. 0,
   or nonzero on an error. */
int zio_ZipGetPos(ZIOZIP *zip, unsigned long *pos, unsigned long *num);
/* Makes the entry at a position from zio_ZipGetPos current. Not while an entry is open. 0, or nonzero on an
   error. */
int zio_ZipSetPos(ZIOZIP *zip, unsigned long pos, unsigned long num);
/* Opens the current entry for reading, from its start. 0, or nonzero on an error. */
int zio_ZipOpenEntry(ZIOZIP *zip);
/* Reads up to len uncompressed bytes of the open entry: how many, 0 at its end, negative on an error. */
int zio_ZipRead(ZIOZIP *zip, void *buf, unsigned int len);
/* The uncompressed position in the open entry. */
long zio_ZipTell(ZIOZIP *zip);
/* Closes the open entry: 0, nonzero on an error (the entry's CRC does not match when read to its end). */
int zio_ZipCloseEntry(ZIOZIP *zip);
/* Closes the archive (and its open entry); the caller still closes the file. */
void zio_ZipClose(ZIOZIP *zip);

/* ---- in-memory inflate --------------------------------------------------------------------------------- */

/* An inflate stream over size bytes of raw deflate data at buf (a gzip image after its 10-byte header). The
   buffer must stay until zio_MemClose. 0 when out of memory. */
ZIOMEM *zio_MemOpen(const unsigned char *buf, unsigned int size);
/* Inflates up to len bytes into buf: how many (fewer at the end of the data, or on damaged data). */
unsigned int zio_MemRead(ZIOMEM *mem, void *buf, unsigned int len);
void zio_MemClose(ZIOMEM *mem);

#endif
