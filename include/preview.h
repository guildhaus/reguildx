/* A save game's preview (src/zig/preview.zig): the 160 x 120 R5G6B5 image ai_ScrImage_arr and its form in the save
   header and the loading screen images, three bytes r, g, b a pixel. */
#ifndef PREVIEW_H
#define PREVIEW_H

/* img: 160 * 120 pixels, rgb: 3 bytes each */
void preview_ToRGB(const unsigned short *img, unsigned char *rgb);
void preview_FromRGB(const unsigned char *rgb, unsigned short *img);

#endif
