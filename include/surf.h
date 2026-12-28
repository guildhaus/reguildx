/* surf.h -- surface scaling and pixel format conversion on locked DDSURFACEDESC2s (0x41ebc0..0x4206d0, original
   file name unknown; the TL has no such unit). Needs <ddraw.h>. Names are ours. */
#ifndef UNK_41EBC0_H
#define UNK_41EBC0_H
#include <windows.h> /* Win32 types */
#include <ddraw.h>   /* DDSURFACEDESC2 */

#ifndef REGUILD_TARGET_tl /* the exe's (DirectDraw surfaces); the TL has neither them nor a caller */
void surf_ScaleBlit(
    DDSURFACEDESC2 *dst,
    DDSURFACEDESC2 *src); /* 0x420140, scales src down into dst */
void surf_Blit(
    DDSURFACEDESC2 *dst, PALETTEENTRY *dstpal, DDSURFACEDESC2 *src,
    PALETTEENTRY *
        srcpal); /* 0x4205c0, copies a same-size src surface into dst, converting the pixel format */
#endif

#endif
