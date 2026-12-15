/* dd_image.h -- an image of the program's own shown in the game window by the display layer (src/tl/d8_vesa.c), in
   place of the game's frame: the movies' (src/sdl3/sdl3_movie.c). No platform or Direct3D types here, so that a
   caller needs neither. */
#ifndef DD_IMAGE_H
#define DD_IMAGE_H

/* shows a w x h image, rows of pitch bytes of 32 bit pixels B, G, R, x (top-down), in the window as dd_Flip shows
   the game's frame: as large as it fits with its shape kept, centred, black bars around it, scaled sharply. The
   game's states are left as they were, and its back buffer too unless Direct3D refused the sharp scaling (the image
   is then drawn into it and presented as dd_Flip's fallback does). 0 when there is no device or Direct3D refused
   (nothing shown) */
int dd_PresentImage(const void *bgrx, int w, int h, int pitch);

/* the image's texture freed (the movie's end; dd_Exit) */
void dd_FreeImage(void);

#endif
