/* d3d.h -- the TL has no Direct3D 6: a unit that includes <d3d.h> for the types the game's headers share with it
   (D3DVECTOR, D3DMATRIX, D3DCOLOR, D3DPRIMITIVETYPE, ...) gets Direct3D 8's, from <d3d8.h>. Upstream's units include
   <d3d.h> for both targets; only the TL's build has include/dx8 on its path, so GildeGold.exe's code still sees
   DirectX 6's. */
#include <d3d8.h>
