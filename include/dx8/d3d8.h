/* d3d8.h -- mingw-w64's <d3d8.h> under the DirectX 8.1 SDK's include guard name as well.

   The TL's headers (ts_texture.h, d3_d3d.h) leave out the DirectX 6 <d3d.h> in a unit that has <d3d8.h> already,
   testing the SDK's guard _D3D8_H_; mingw-w64 guards its header with __WINE_D3D8_H. The two headers cannot share a
   unit: they define the same Direct3D types and enumerators. Only the TL's build has include/dx8 on its path. */
#include_next <d3d8.h>
#ifndef _D3D8_H_
#define _D3D8_H_
#endif
