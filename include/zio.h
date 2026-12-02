/* zio: the compression the game uses, behind one interface (its only caller is vfs.c). Three parts:
   gzip files (saves; every other disk file passes through unchanged), zip archives (Resources/*.bin) and
   an in-memory inflate stream (a save received over the network). Implemented in Zig: src/zig/zio.zig, and
   src/zig/zio_c.zig as this C side of it (it opens the files by path and allocates with malloc);
   tests/zio_test.zig checks what the game relies on. */

#ifndef ZIO_H
#define ZIO_H

typedef struct ZIOGZ ZIOGZ;   /* an open gzip file */
typedef struct ZIOZIP ZIOZIP; /* an open zip archive, with a current entry */
typedef struct ZIOMEM ZIOMEM; /* an inflate stream over a memory buffer */

/* ---- gzip files ---------------------------------------------------------------------------------------- */

/* Opens path; mode "rb" read, "wb" write (the game opens every file binary). A file read that is not gzip
   is read as it is. 0 when the file cannot be opened. */
ZIOGZ *zio_GzOpen(const char *path, const char *mode);
/* Reads up to len uncompressed bytes: how many, 0 at the end, -1 on a data or read error (and after it). */
int zio_GzRead(ZIOGZ *gz, void *buf, unsigned int len);
/* Compresses len bytes into the file: how many were taken. */
int zio_GzWrite(ZIOGZ *gz, const void *buf, unsigned int len);
/* Moves to an uncompressed position, origin SEEK_SET or SEEK_CUR (not SEEK_END). Reading: anywhere (a
   backward seek starts over); writing: only forward (zeros are written). The new position, -1 on failure. */
long zio_GzSeek(ZIOGZ *gz, long offset, int origin);
/* The uncompressed position. */
long zio_GzTell(ZIOGZ *gz);
/* Closes the file (a written file gets its end); 0, or nonzero on an error. */
int zio_GzClose(ZIOGZ *gz);

/* ---- zip archives -------------------------------------------------------------------------------------- */

/* Opens a zip archive; its first entry is current. 0 when it cannot be opened or is not a zip. */
ZIOZIP *zio_ZipOpen(const char *path);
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
/* Closes the archive (and its open entry). */
void zio_ZipClose(ZIOZIP *zip);

/* ---- in-memory inflate --------------------------------------------------------------------------------- */

/* An inflate stream over size bytes of raw deflate data at buf (a gzip image after its 10-byte header). The
   buffer must stay until zio_MemClose. 0 when out of memory. */
ZIOMEM *zio_MemOpen(const unsigned char *buf, unsigned int size);
/* Inflates up to len bytes into buf: how many (fewer at the end of the data, or on damaged data). */
unsigned int zio_MemRead(ZIOMEM *mem, void *buf, unsigned int len);
void zio_MemClose(ZIOMEM *mem);

#endif
