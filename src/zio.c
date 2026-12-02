/* zio over zlib 1.1.3 and its minizip (gzio.c, unzip.c, inflate.c, ...): each call maps onto the zlib call
   vfs.c used to make itself. See include/zio.h. */

#include <stdlib.h>
#include "zio.h"
#include "zlib.h"
#include "unzip.h"

/* ---- gzip files ---------------------------------------------------------------------------------------- */

ZIOGZ *zio_GzOpen(const char *path, const char *mode) { return (ZIOGZ *)gzopen(path, mode); }

int zio_GzRead(ZIOGZ *gz, void *buf, unsigned int len) { return gzread((gzFile)gz, buf, len); }

int zio_GzWrite(ZIOGZ *gz, const void *buf, unsigned int len) { return gzwrite((gzFile)gz, (voidp)buf, len); }

long zio_GzSeek(ZIOGZ *gz, long offset, int origin) { return gzseek((gzFile)gz, offset, origin); }

long zio_GzTell(ZIOGZ *gz) { return gztell((gzFile)gz); }

int zio_GzClose(ZIOGZ *gz) { return gzclose((gzFile)gz); }

/* ---- zip archives -------------------------------------------------------------------------------------- */

ZIOZIP *zio_ZipOpen(const char *path) { return (ZIOZIP *)unzOpen(path); }

int zio_ZipEntry(ZIOZIP *zip, char *name, unsigned int namesize, unsigned long *size, unsigned long *date) {
  unz_file_info info;
  int err;

  err = unzGetCurrentFileInfo((unzFile)zip, &info, name, namesize, 0, 0, 0, 0);
  if (err == UNZ_OK) {
    *size = info.uncompressed_size;
    *date = info.dosDate;
  }
  return err;
}

int zio_ZipNext(ZIOZIP *zip) { return unzGoToNextFile((unzFile)zip); }

int zio_ZipGetPos(ZIOZIP *zip, unsigned long *pos, unsigned long *num) {
  return unzGetFilePos((unzFile)zip, pos, num);
}

int zio_ZipSetPos(ZIOZIP *zip, unsigned long pos, unsigned long num) {
  return unzGoToFilePos((unzFile)zip, pos, num);
}

int zio_ZipOpenEntry(ZIOZIP *zip) { return unzOpenCurrentFile((unzFile)zip); }

int zio_ZipRead(ZIOZIP *zip, void *buf, unsigned int len) { return unzReadCurrentFile((unzFile)zip, buf, len); }

long zio_ZipTell(ZIOZIP *zip) { return unztell((unzFile)zip); }

int zio_ZipCloseEntry(ZIOZIP *zip) { return unzCloseCurrentFile((unzFile)zip); }

void zio_ZipClose(ZIOZIP *zip) { unzClose((unzFile)zip); } /* closes an open entry too */

/* ---- in-memory inflate --------------------------------------------------------------------------------- */

ZIOMEM *zio_MemOpen(const unsigned char *buf, unsigned int size) {
  z_stream *zs;

  zs = (z_stream *)malloc(sizeof(z_stream));
  if (zs) {
    zs->next_in = (Bytef *)buf;
    zs->avail_in = size;
    zs->next_out = 0;
    zs->avail_out = 0;
    zs->zalloc = 0;
    zs->zfree = 0;
    if (inflateInit2(zs, -MAX_WBITS) != Z_OK) {
      free(zs);
      zs = 0;
    }
  }
  return (ZIOMEM *)zs;
}

unsigned int zio_MemRead(ZIOMEM *mem, void *buf, unsigned int len) {
  z_stream *zs = (z_stream *)mem;

  zs->next_out = buf;
  zs->avail_out = len;
  inflate(zs, Z_SYNC_FLUSH);
  return len - zs->avail_out;
}

void zio_MemClose(ZIOMEM *mem) {
  inflateEnd((z_stream *)mem);
  free(mem);
}
