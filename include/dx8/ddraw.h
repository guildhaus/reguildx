/* ddraw.h -- the TL has no DirectDraw: upstream's units include <ddraw.h> for GildeGold.exe's surfaces, and the TL's
   build (the only one with include/dx8 on its path) gets nothing from it, so a DirectDraw name in a TL unit does not
   compile. */
#include <windows.h>
