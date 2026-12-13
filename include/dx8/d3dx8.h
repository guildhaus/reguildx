/* d3dx8.h -- the part of D3DX 8 that GildeGold_TL.exe uses, implemented by src/zig/d3dx8.zig.

   D3DX 8 was a static library of the DirectX 8.1 SDK (d3dx8.lib); mingw-w64 has neither it nor its headers. This
   header declares what the TL's sources call, with the SDK's names, types, values and calling conventions (WINAPI),
   and the COM interfaces in the SDK's vtable order (ID3DXMesh, ID3DXRenderToSurface, ID3DXFont, ID3DXBuffer), so
   the sources compile unchanged. Only the TL's build has include/dx8 on its include path. */
#ifndef REGUILDX_D3DX8_H
#define REGUILDX_D3DX8_H

#include <limits.h>
#include <d3d8.h>

/* the SDK's include guards: include/d3_vec.h tells a unit on <d3dx8.h> by __D3DX8MATH_H__ */
#define __D3DX8_H__
#define __D3DX8MATH_H__
#define __D3DX8CORE_H__
#define __D3DX8MESH_H__
#define __D3DX8TEX_H__

#ifdef __cplusplus
extern "C" {
#endif

#define D3DX_DEFAULT ((UINT)-1)

/* ---- d3dx8math.h ------------------------------------------------------------------------------------------- */

typedef D3DMATRIX D3DXMATRIX, *LPD3DXMATRIX;
typedef D3DVECTOR D3DXVECTOR3, *LPD3DXVECTOR3;

typedef struct D3DXVECTOR2 {
  FLOAT x, y;
} D3DXVECTOR2, *LPD3DXVECTOR2;

typedef struct D3DXVECTOR4 {
  FLOAT x, y, z, w;
} D3DXVECTOR4, *LPD3DXVECTOR4;

typedef struct D3DXPLANE {
  FLOAT a, b, c, d;
} D3DXPLANE, *LPD3DXPLANE;

/* inline in the SDK (d3dx8math.inl) */
static __inline D3DXMATRIX *D3DXMatrixIdentity(D3DXMATRIX *pOut) {
  pOut->_12 = pOut->_13 = pOut->_14 = pOut->_21 = pOut->_23 = pOut->_24 = pOut->_31 = pOut->_32 = pOut->_34 =
      pOut->_41 = pOut->_42 = pOut->_43 = 0.0f;
  pOut->_11 = pOut->_22 = pOut->_33 = pOut->_44 = 1.0f;
  return pOut;
}

D3DXVECTOR3 *WINAPI D3DXVec3TransformCoord(D3DXVECTOR3 *pOut, CONST D3DXVECTOR3 *pV, CONST D3DXMATRIX *pM);
D3DXVECTOR3 *WINAPI D3DXVec3TransformNormal(D3DXVECTOR3 *pOut, CONST D3DXVECTOR3 *pV, CONST D3DXMATRIX *pM);
D3DXVECTOR3 *WINAPI D3DXVec3Project(D3DXVECTOR3 *pOut, CONST D3DXVECTOR3 *pV, CONST D3DVIEWPORT8 *pViewport,
                                    CONST D3DXMATRIX *pProjection, CONST D3DXMATRIX *pView, CONST D3DXMATRIX *pWorld);

D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *pOut, CONST D3DXMATRIX *pM1, CONST D3DXMATRIX *pM2);
D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *pOut, CONST D3DXMATRIX *pM);
D3DXMATRIX *WINAPI D3DXMatrixInverse(D3DXMATRIX *pOut, FLOAT *pDeterminant, CONST D3DXMATRIX *pM);
D3DXMATRIX *WINAPI D3DXMatrixTranslation(D3DXMATRIX *pOut, FLOAT x, FLOAT y, FLOAT z);
D3DXMATRIX *WINAPI D3DXMatrixRotationX(D3DXMATRIX *pOut, FLOAT Angle);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *pOut, FLOAT fovy, FLOAT Aspect, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterLH(D3DXMATRIX *pOut, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn,
                                              FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixShadow(D3DXMATRIX *pOut, CONST D3DXVECTOR4 *pLight, CONST D3DXPLANE *pPlane);
D3DXMATRIX *WINAPI D3DXMatrixReflect(D3DXMATRIX *pOut, CONST D3DXPLANE *pPlane);

D3DXPLANE *WINAPI D3DXPlaneNormalize(D3DXPLANE *pOut, CONST D3DXPLANE *pP);
D3DXPLANE *WINAPI D3DXPlaneFromPointNormal(D3DXPLANE *pOut, CONST D3DXVECTOR3 *pPoint, CONST D3DXVECTOR3 *pNormal);
D3DXPLANE *WINAPI D3DXPlaneFromPoints(D3DXPLANE *pOut, CONST D3DXVECTOR3 *pV1, CONST D3DXVECTOR3 *pV2,
                                      CONST D3DXVECTOR3 *pV3);
D3DXPLANE *WINAPI D3DXPlaneTransform(D3DXPLANE *pOut, CONST D3DXPLANE *pP, CONST D3DXMATRIX *pM);

/* ---- d3dx8core.h ------------------------------------------------------------------------------------------- */

typedef struct ID3DXBuffer ID3DXBuffer, *LPD3DXBUFFER;
typedef struct ID3DXFont ID3DXFont, *LPD3DXFONT;
typedef struct ID3DXRenderToSurface ID3DXRenderToSurface, *LPD3DXRENDERTOSURFACE;

typedef struct ID3DXBufferVtbl {
  HRESULT(WINAPI *QueryInterface)(ID3DXBuffer *This, REFIID iid, LPVOID *ppv);
  ULONG(WINAPI *AddRef)(ID3DXBuffer *This);
  ULONG(WINAPI *Release)(ID3DXBuffer *This);
  LPVOID(WINAPI *GetBufferPointer)(ID3DXBuffer *This);
  DWORD(WINAPI *GetBufferSize)(ID3DXBuffer *This);
} ID3DXBufferVtbl;
struct ID3DXBuffer {
  CONST ID3DXBufferVtbl *lpVtbl;
};

typedef struct ID3DXFontVtbl {
  HRESULT(WINAPI *QueryInterface)(ID3DXFont *This, REFIID iid, LPVOID *ppv);
  ULONG(WINAPI *AddRef)(ID3DXFont *This);
  ULONG(WINAPI *Release)(ID3DXFont *This);
  HRESULT(WINAPI *GetDevice)(ID3DXFont *This, LPDIRECT3DDEVICE8 *ppDevice);
  HRESULT(WINAPI *GetLogFont)(ID3DXFont *This, LOGFONTA *pLogFont);
  HRESULT(WINAPI *Begin)(ID3DXFont *This);
  INT(WINAPI *DrawTextA)(ID3DXFont *This, LPCSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
  INT(WINAPI *DrawTextW)(ID3DXFont *This, LPCWSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
  HRESULT(WINAPI *End)(ID3DXFont *This);
  HRESULT(WINAPI *OnLostDevice)(ID3DXFont *This);
  HRESULT(WINAPI *OnResetDevice)(ID3DXFont *This);
} ID3DXFontVtbl;
struct ID3DXFont {
  CONST ID3DXFontVtbl *lpVtbl;
};

typedef struct _D3DXRTS_DESC {
  UINT Width;
  UINT Height;
  D3DFORMAT Format;
  BOOL DepthStencil;
  D3DFORMAT DepthStencilFormat;
} D3DXRTS_DESC;

typedef struct ID3DXRenderToSurfaceVtbl {
  HRESULT(WINAPI *QueryInterface)(ID3DXRenderToSurface *This, REFIID iid, LPVOID *ppv);
  ULONG(WINAPI *AddRef)(ID3DXRenderToSurface *This);
  ULONG(WINAPI *Release)(ID3DXRenderToSurface *This);
  HRESULT(WINAPI *GetDevice)(ID3DXRenderToSurface *This, LPDIRECT3DDEVICE8 *ppDevice);
  HRESULT(WINAPI *GetDesc)(ID3DXRenderToSurface *This, D3DXRTS_DESC *pDesc);
  HRESULT(WINAPI *BeginScene)(ID3DXRenderToSurface *This, LPDIRECT3DSURFACE8 pSurface,
                              CONST D3DVIEWPORT8 *pViewport);
  HRESULT(WINAPI *EndScene)(ID3DXRenderToSurface *This);
  HRESULT(WINAPI *OnLostDevice)(ID3DXRenderToSurface *This);
  HRESULT(WINAPI *OnResetDevice)(ID3DXRenderToSurface *This);
} ID3DXRenderToSurfaceVtbl;
struct ID3DXRenderToSurface {
  CONST ID3DXRenderToSurfaceVtbl *lpVtbl;
};

HRESULT WINAPI D3DXCreateFont(LPDIRECT3DDEVICE8 pDevice, HFONT hFont, LPD3DXFONT *ppFont);
HRESULT WINAPI D3DXCreateRenderToSurface(LPDIRECT3DDEVICE8 pDevice, UINT Width, UINT Height, D3DFORMAT Format,
                                         BOOL DepthStencil, D3DFORMAT DepthStencilFormat,
                                         LPD3DXRENDERTOSURFACE *ppRenderToSurface);

/* ---- d3dx8mesh.h ------------------------------------------------------------------------------------------- */

enum _D3DXMESH {
  D3DXMESH_32BIT = 0x001,
  D3DXMESH_DONOTCLIP = 0x002,
  D3DXMESH_POINTS = 0x004,
  D3DXMESH_RTPATCHES = 0x008,
  D3DXMESH_NPATCHES = 0x4000,
  D3DXMESH_VB_SYSTEMMEM = 0x010,
  D3DXMESH_VB_MANAGED = 0x020,
  D3DXMESH_VB_WRITEONLY = 0x040,
  D3DXMESH_VB_DYNAMIC = 0x080,
  D3DXMESH_VB_SOFTWAREPROCESSING = 0x8000,
  D3DXMESH_IB_SYSTEMMEM = 0x100,
  D3DXMESH_IB_MANAGED = 0x200,
  D3DXMESH_IB_WRITEONLY = 0x400,
  D3DXMESH_IB_DYNAMIC = 0x800,
  D3DXMESH_IB_SOFTWAREPROCESSING = 0x10000,
  D3DXMESH_VB_SHARE = 0x1000,
  D3DXMESH_USEHWONLY = 0x2000,
  D3DXMESH_SYSTEMMEM = 0x110,
  D3DXMESH_MANAGED = 0x220,
  D3DXMESH_WRITEONLY = 0x440,
  D3DXMESH_DYNAMIC = 0x880,
  D3DXMESH_SOFTWAREPROCESSING = 0x18000,
};

enum _D3DXMESHOPT {
  D3DXMESHOPT_COMPACT = 0x01000000,
  D3DXMESHOPT_ATTRSORT = 0x02000000,
  D3DXMESHOPT_VERTEXCACHE = 0x04000000,
  D3DXMESHOPT_STRIPREORDER = 0x08000000,
  D3DXMESHOPT_IGNOREVERTS = 0x10000000,
  D3DXMESHOPT_SHAREVB = 0x1000,
};

typedef struct _D3DXATTRIBUTERANGE {
  DWORD AttribId;
  DWORD FaceStart;
  DWORD FaceCount;
  DWORD VertexStart;
  DWORD VertexCount;
} D3DXATTRIBUTERANGE, *LPD3DXATTRIBUTERANGE;

enum _D3DXWELDEPSILONSFLAGS {
  D3DXWELDEPSILONS_WELDALL = 0x1,
  D3DXWELDEPSILONS_WELDPARTIALMATCHES = 0x2,
  D3DXWELDEPSILONS_DONOTREMOVEVERTICES = 0x4,
};

typedef struct _D3DXWELDEPSILONS {
  FLOAT SkinWeights;
  FLOAT Normal;
  FLOAT Tex[8];
  DWORD Flags;
} D3DXWELDEPSILONS, *LPD3DXWELDEPSILONS;

#define MAX_FVF_DECL_SIZE 20

typedef struct ID3DXMesh ID3DXMesh, *LPD3DXMESH;

typedef struct ID3DXMeshVtbl {
  /* IUnknown */
  HRESULT(WINAPI *QueryInterface)(ID3DXMesh *This, REFIID iid, LPVOID *ppv);
  ULONG(WINAPI *AddRef)(ID3DXMesh *This);
  ULONG(WINAPI *Release)(ID3DXMesh *This);
  /* ID3DXBaseMesh */
  HRESULT(WINAPI *DrawSubset)(ID3DXMesh *This, DWORD AttribId);
  DWORD(WINAPI *GetNumFaces)(ID3DXMesh *This);
  DWORD(WINAPI *GetNumVertices)(ID3DXMesh *This);
  DWORD(WINAPI *GetFVF)(ID3DXMesh *This);
  HRESULT(WINAPI *GetDeclaration)(ID3DXMesh *This, DWORD Declaration[MAX_FVF_DECL_SIZE]);
  DWORD(WINAPI *GetOptions)(ID3DXMesh *This);
  HRESULT(WINAPI *GetDevice)(ID3DXMesh *This, LPDIRECT3DDEVICE8 *ppDevice);
  HRESULT(WINAPI *CloneMeshFVF)(ID3DXMesh *This, DWORD Options, DWORD FVF, LPDIRECT3DDEVICE8 pD3DDevice,
                                LPD3DXMESH *ppCloneMesh);
  HRESULT(WINAPI *CloneMesh)(ID3DXMesh *This, DWORD Options, CONST DWORD *pDeclaration,
                             LPDIRECT3DDEVICE8 pD3DDevice, LPD3DXMESH *ppCloneMesh);
  HRESULT(WINAPI *GetVertexBuffer)(ID3DXMesh *This, LPDIRECT3DVERTEXBUFFER8 *ppVB);
  HRESULT(WINAPI *GetIndexBuffer)(ID3DXMesh *This, LPDIRECT3DINDEXBUFFER8 *ppIB);
  HRESULT(WINAPI *LockVertexBuffer)(ID3DXMesh *This, DWORD Flags, BYTE **ppData);
  HRESULT(WINAPI *UnlockVertexBuffer)(ID3DXMesh *This);
  HRESULT(WINAPI *LockIndexBuffer)(ID3DXMesh *This, DWORD Flags, BYTE **ppData);
  HRESULT(WINAPI *UnlockIndexBuffer)(ID3DXMesh *This);
  HRESULT(WINAPI *GetAttributeTable)(ID3DXMesh *This, D3DXATTRIBUTERANGE *pAttribTable, DWORD *pAttribTableSize);
  HRESULT(WINAPI *ConvertPointRepsToAdjacency)(ID3DXMesh *This, CONST DWORD *pPRep, DWORD *pAdjacency);
  HRESULT(WINAPI *ConvertAdjacencyToPointReps)(ID3DXMesh *This, CONST DWORD *pAdjacency, DWORD *pPRep);
  HRESULT(WINAPI *GenerateAdjacency)(ID3DXMesh *This, FLOAT Epsilon, DWORD *pAdjacency);
  /* ID3DXMesh */
  HRESULT(WINAPI *LockAttributeBuffer)(ID3DXMesh *This, DWORD Flags, DWORD **ppData);
  HRESULT(WINAPI *UnlockAttributeBuffer)(ID3DXMesh *This);
  HRESULT(WINAPI *Optimize)(ID3DXMesh *This, DWORD Flags, CONST DWORD *pAdjacencyIn, DWORD *pAdjacencyOut,
                            DWORD *pFaceRemap, LPD3DXBUFFER *ppVertexRemap, LPD3DXMESH *ppOptMesh);
  HRESULT(WINAPI *OptimizeInplace)(ID3DXMesh *This, DWORD Flags, CONST DWORD *pAdjacencyIn, DWORD *pAdjacencyOut,
                                   DWORD *pFaceRemap, LPD3DXBUFFER *ppVertexRemap);
} ID3DXMeshVtbl;
struct ID3DXMesh {
  CONST ID3DXMeshVtbl *lpVtbl;
};

HRESULT WINAPI D3DXCreateMeshFVF(DWORD NumFaces, DWORD NumVertices, DWORD Options, DWORD FVF,
                                 LPDIRECT3DDEVICE8 pD3D, LPD3DXMESH *ppMesh);
HRESULT WINAPI D3DXWeldVertices(CONST LPD3DXMESH pMesh, LPD3DXWELDEPSILONS pEpsilons, CONST DWORD *pAdjacencyIn,
                                DWORD *pAdjacencyOut, DWORD *pFaceRemap, LPD3DXBUFFER *ppVertexRemap);

/* ---- d3dx8tex.h -------------------------------------------------------------------------------------------- */

#define D3DX_FILTER_NONE (1 << 0)
#define D3DX_FILTER_POINT (2 << 0)
#define D3DX_FILTER_LINEAR (3 << 0)
#define D3DX_FILTER_TRIANGLE (4 << 0)
#define D3DX_FILTER_BOX (5 << 0)
#define D3DX_FILTER_MIRROR_U (1 << 16)
#define D3DX_FILTER_MIRROR_V (2 << 16)
#define D3DX_FILTER_MIRROR_W (4 << 16)
#define D3DX_FILTER_MIRROR (7 << 16)
#define D3DX_FILTER_DITHER (8 << 16)

typedef enum _D3DXIMAGE_FILEFORMAT {
  D3DXIFF_BMP = 0,
  D3DXIFF_JPG = 1,
  D3DXIFF_TGA = 2,
  D3DXIFF_PNG = 3,
  D3DXIFF_DDS = 4,
  D3DXIFF_PPM = 5,
  D3DXIFF_DIB = 6,
  D3DXIFF_FORCE_DWORD = 0x7fffffff
} D3DXIMAGE_FILEFORMAT;

typedef struct _D3DXIMAGE_INFO {
  UINT Width;
  UINT Height;
  UINT Depth;
  UINT MipLevels;
  D3DFORMAT Format;
  D3DRESOURCETYPE ResourceType;
  D3DXIMAGE_FILEFORMAT ImageFileFormat;
} D3DXIMAGE_INFO;

HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE8 pDevice, UINT Width, UINT Height, UINT MipLevels, DWORD Usage,
                                 D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DTEXTURE8 *ppTexture);
HRESULT WINAPI D3DXCreateTextureFromFileInMemoryEx(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize,
                                                   UINT Width, UINT Height, UINT MipLevels, DWORD Usage,
                                                   D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter,
                                                   D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo,
                                                   PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture);
HRESULT WINAPI D3DXFilterTexture(LPDIRECT3DBASETEXTURE8 pBaseTexture, CONST PALETTEENTRY *pPalette, UINT SrcLevel,
                                 DWORD Filter);
HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette,
                                          CONST RECT *pDestRect, LPDIRECT3DSURFACE8 pSrcSurface,
                                          CONST PALETTEENTRY *pSrcPalette, CONST RECT *pSrcRect, DWORD Filter,
                                          D3DCOLOR ColorKey);
HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat,
                                      LPDIRECT3DSURFACE8 pSrcSurface, CONST PALETTEENTRY *pSrcPalette,
                                      CONST RECT *pSrcRect);

#ifdef __cplusplus
}
#endif

#endif
