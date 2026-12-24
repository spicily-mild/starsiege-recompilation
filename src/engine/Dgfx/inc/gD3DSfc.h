//----------------------------------------------------------------------------
//
//  $Workfile:   gd3dsfc.h  $
//  $Version$
//  $Revision:     $
//
//  DESCRIPTION:  Direct3D gfx interface surface and function table.
//
//  These functions are prototypes for the glue functions for all of the 
//  primitives that go into the function table in FN_TABLE.H.  This surface is
//  modeled on the Glide 3DFx surface in gglidesfc.h.  The Direct3D Functions
//  currently use the DirectPrimitive Interface
//  
//----------------------------------------------------------------------------

#ifndef _GD3DSFC_H_
#define _GD3DSFC_H_

//Includes
#include <base.h>
#include <tVector.h>

#include <d3d.h>
#include <d3dcaps.h>
#include <d3dtypes.h>

#include "g_surfac.h"

#ifdef __BORLANDC__
#pragma option -a4
#endif
#ifdef _MSC_VER
#pragma pack(push,4)
#endif


// Forward declarations
struct GFXDeviceDescriptor;

namespace Direct3D {


// Function pointer types to set shade, haze, and alpha values...
//
class Surface;
typedef void (*fnVertexSetAlpha)(Surface*, D3DTLVERTEX*, const GFXColorInfoF*);
typedef void (*fnVertexSetShade)(Surface*, D3DTLVERTEX*, const GFXColorInfoF*);
typedef void (*fnVertexSetHaze)(Surface*,  D3DTLVERTEX*, const GFXColorInfoF*);

void setHazeNone(Surface*,      D3DTLVERTEX*, const GFXColorInfoF*);
void setHazeConstant(Surface*,  D3DTLVERTEX*, const GFXColorInfoF*);
void setHazeVertex(Surface*,    D3DTLVERTEX*, const GFXColorInfoF*);
void setShadeNone(Surface*,     D3DTLVERTEX*, const GFXColorInfoF*);
void setShadeConstant(Surface*, D3DTLVERTEX*, const GFXColorInfoF*);
void setShadeVertex(Surface*,   D3DTLVERTEX*, const GFXColorInfoF*);
void setAlphaNone(Surface*,     D3DTLVERTEX*, const GFXColorInfoF*);
void setAlphaConstant(Surface*, D3DTLVERTEX*, const GFXColorInfoF*);
void setAlphaVertex(Surface*,   D3DTLVERTEX*, const GFXColorInfoF*);


// Used in the DevResVector to map width-height resolutions to their DDraw
//  surface descriptions
typedef struct _modeDescription {
   Point2I res;
   Int32   bpp;
   
   DDSURFACEDESC ddSDesc;
} modeDescription;

// D3D5: a plain text log (d3d5.log), only while $pref::D3D::Log is true: the modes found, every resolution
//  change and why a size was or was not used (the release build drops every AssertWarn)
void d3d5Log(const char* in_fmt, ...);


//------------------------------------------------------------------------------
//-------------------------------------- Direct3D::Surface
//

class TextureCache;
class HandleCache;

class Surface : public GFXSurface
{
   friend class TextureCache;

   struct D3DDeviceDescriptor {
      bool          valid;
      GUID          deviceGUID;
      D3DDEVICEDESC devDesc;
      char*         devName;
      
      bool  canDoMipmaps;
      DWORD filterMode;

      bool  colorLightMaps;
      bool  lightMapInverted;
      DWORD lightMapMode;

      bool canFilter;
      bool canDoTwoPass;
      bool canDoColorKey;
      bool driverAlphaInverted;
      bool driverAlphaCmp;
   };

   struct RenderState {
      D3DTEXTUREHANDLE  textureHandle;
      D3DTEXTUREADDRESS textureAddress;
      BOOL              texturePerspective;
      BOOL              wrapU;
      BOOL              wrapV;
      BOOL              zEnable;
      D3DFILLMODE       fillMode;
      D3DSHADEMODE      shadeMode;
      BOOL              zWriteEnable;
      BOOL              alphaTestEnable;
      D3DTEXTUREFILTER  textureMag;
      D3DTEXTUREFILTER  textureMin;
      D3DBLEND          srcBlend;
      D3DBLEND          destBlend;
      D3DTEXTUREBLEND   textureMapBlend;
      D3DCULL           cullMode;
      D3DCMPFUNC        zFunc;
      D3DFIXED          alphaRef;
      D3DCMPFUNC        alphaFunc;
      BOOL              blendEnable;
      BOOL              fogEnable;
      BOOL              zVisible;
      D3DCOLOR          fogColor;
      BOOL              colorKeyEnable;
      BOOL              alphaBlendEnable;
   };

   void _setRenderState(const DWORD in_stateType, const DWORD in_state,
                                DWORD* io_pCurrState);

   static bool initialized;
   
   // DirectX Interface objects, class Level, initialized by init(), except for
   //  pD3DDevice2Vector
   static Vector<char *>            pDDNameVector;
   static Vector<IDirectDraw2*>     pDD2Vector;
   static Vector<LPSTR>             pD3DNameVector;
   static Vector<IDirect3D2*>       pD3D2Vector;
   static Vector<IDirect3DDevice2*> pD3DDevice2Vector;

   // Since we get the GUIDs for a device when init() is called,
   //  but cannot _create_ the devices until we create the DDSurface
   //  in create(), we need a place to store the GUIDs for easy retreval
   static Vector<D3DDeviceDescriptor> D3DDevDescVector;
   
   // Holds allowed video modes for each device, after describeDevices is called
   static Vector<Vector<modeDescription>*> DevResVector;

   // State variables used to keep track of vertices and polys emitted from GFX,
   //  which are then passed to D3D...
   //
   enum { MAX_NUM_VERTICES = 100 };
   bool        lightMapsEnabled;
   bool        polyBegun;
   Int32       numVerticesEmitted;
   D3DTLVERTEX pD3DTLVertexBuffer[MAX_NUM_VERTICES];

   Int32        numQueueVerts;
   D3DTLVERTEX* pD3DTLQueueBuffer;

   static HWND D3DSurfaceHWnd;
   static bool cooperativeLevelSet;
   
   static Int32 modeWidth;
   static Int32 modeHeight;
   static Int32 modeDepth;

   // object Level interfaces, initialized by create()
   IDirectDrawPalette*  pDDPalette;
   IDirectDrawSurface2* pDDFront;

   IDirectDrawSurface2* pDDBack;
   IDirectDrawSurface2* pZBuffer;
   IDirect3DViewport2*  pViewport;

   IDirect3DMaterial2*  pBGMaterial;
   D3DMATERIALHANDLE    hBGMaterial;
   PALETTEENTRY         currBGColor;

   Int32                deviceMinorId;

   // Texture cache, and our storage of the current renderstate...
   TextureCache* _pTextureCache;
   HandleCache*  _pHandleCache;

   // To let the texture cache know how much memory is left...
   //
   DWORD getFreeTextureMemory();
   static DWORD getTotalSurfaceMemory(const Int32 in_deviceMinorId);

   // Required virtual functions for implementing GFXSurface interface...
   //
   Bool _setPalette(GFXPalette *lpPalette, Int32 in_start, Int32 in_count, bool);
   void _setGamma();
//D3D5: GFXSurface::_lock now takes the lock mode
//   void _lock();
   void _lock(const GFXLockMode in_lockMode);
   void _unlock();
   void _lockDC();
   void _unlockDC();


   void emitTexturePoly(DWORD      in_key,
                                const bool in_bitmapOverride,
                                const bool in_clamp);
   void emitTwoPassPoly();
   void emitConstantPoly();
   void applyAlphaSourceBlend(const bool in_textured);   // D3D5: the OpenGL device's blend per alpha source
   void set2dPrimitiveState();     // D3D5: opaque, unfogged, untextured lines and points

   // D3D5: the full-screen tint (damage flash, simGuiTSCtrl.cpp) drawn at flip, as
   //  OpenGL::Surface::flip; GFXSurface's own setSurfaceAlphaBlend is a no-op
   ColorF d3d5AlphaColor;
   float  d3d5AlphaBlend;
  public:
   void setSurfaceAlphaBlend(ColorF *color, float alpha);
  private:
   // D3D5: the flip chain's size (the display mode). getWidth/getHeight (surfaceWidth/Height) may be
   //  smaller: the shell's 640x480 is drawn into the top-left of the back buffer and scaled to the screen at flip
   Int32 d3d5DisplayW;
   Int32 d3d5DisplayH;
   // D3D5 release 3 (menus): with $pref::D3D::ShellFullRes the shell keeps its 640x480 units, but every vertex is scaled
   //  just before it is drawn, into the area of the back buffer that flip then copies 1:1. An edge at X in the shell's
   //  units goes to X * scale + origin; the origin holds Direct3D 5's half pixel (centres on whole numbers) and 1/64
   //  more, which keeps edges and texel borders off exact pixel centres.
   bool  d3d5Scaled;
   RECT  d3d5Area;       // the frame's place on the display (d3d5CalcArea)
   float d3d5ScaleX, d3d5ScaleY, d3d5OriginX, d3d5OriginY;
   void  d3d5CalcArea(RECT* out_area) const;
   void  d3d5MapVerts(D3DTLVERTEX* io_pVerts, const Int32 in_num, const float in_add) const;
   void  d3d5ScaledLine();
  public:
   void  d3d5SetLogicalSize(Int32 in_width, Int32 in_height);
   Int32 d3d5DisplayWidth() const  { return d3d5DisplayW; }
   Int32 d3d5DisplayHeight() const { return d3d5DisplayH; }
  private:

  public:
   Surface(Int32 in_deviceMinorId);
   ~Surface();

   // Hack to allow direct access to drawprim for lines and points...
   //
   IDirect3DDevice2* getD3DDevice2() const { return pD3DDevice2Vector[deviceMinorId]; }

   //D3D5: for FlushTexture, which may come while the surface is not locked
   TextureCache* getTextureCacheAlways() const { return _pTextureCache; }
   float d3d5GammaF(const float in_c) const;   // D3D5: pow(c, 1/gamma); c itself at 1.0

   void  processMessage(const int   in_argc,
                                const char* in_argv[]);
   DWORD getCaps();

   static GFXSurface * create(HWND hwnd, Int32 in_width, Int32 in_height,
                                      Int32 deviceMinorId);

   static bool setDisplayMode(Int32 in_width, Int32 in_height,
                                      Int32 in_bitDepth, Int32 in_deviceMinorId);
   static void restoreDisplayMode(HWND in_hWnd, Int32 in_deviceMinorId);

   static BOOL    enumDDCallback(LPGUID lpGUID, LPSTR lpDriverDescription,
                                         LPSTR lpDriverName);
   static HRESULT enumD3DCallback(LPGUID, LPSTR, LPSTR, LPD3DDEVICEDESC,
                                          LPD3DDEVICEDESC, LPVOID);
   static bool init(HWND hWnd);
   static void free();

   //-------------------------------------- Render state variables
   //
   // D3D Render states
   RenderState        renderState;
   static RenderState defaultRenderState;

   // GFX Renderstate variables
   bool          draw3DBegun;

   bool   transparencyEnabled;
   int    isZEnabled;
   bool   isFogEnabled;
   bool   isWrapEnabled;
   bool   isShadeEnabled;

   D3DCOLORVALUE fillColor;
   D3DCOLORVALUE hazeColor;
   D3DCOLORVALUE shadeColor;

   float  constantAlpha;
   float  constantHaze;

   //D3D5: kept for the final table's SetClipPlanes (as OpenGL::Surface m_nearClipPlane/m_farClipPlane);
   // this device's z is the engine's near/z as given, so nothing reads them yet
   float  nearClipPlane;
   float  farClipPlane;

   fnVertexSetAlpha  vertexAlpher;
   fnVertexSetShade  vertexShader;
   fnVertexSetHaze   vertexHazer;

//D3D5: GFXColorModel was dropped from the engine (no SetColorModel slot in d_funcs.h)
//   GFXColorModel     colorModel;
   GFXShadeSource    shadeSource;
   GFXAlphaSource    alphaSource;
   GFXHazeSource     hazeSource;
   GFXFillMode       fillMode;

   // Internal state maintanence functions...
   const RenderState* getRenderState() const { return &renderState; }
   void               setRenderState(const DWORD in_stateType, const DWORD in_state);
   void               refreshRenderState();
   void               setDefaultRenderState();

   void setColorKey(const bool in_enabled,       const bool in_hardenState = false);
   void setFogEnable(const bool in_enabled,      const bool in_hardenState = false);
   void setFilterEnable(const bool in_enabled,   const bool in_hardenState = false);
   void setZEnable(const int in_state,           const bool in_hardenState = false);
   void setWrapEnable(const bool in_enabled,     const bool in_hardenState = false);
   void setShadeEnable(const bool in_enabled,    const bool in_hardenState = false);

   //D3D5: called by Dynamix's unfinished PolyQueue (gD3DPQueue.cpp) but never written; the queue
   // is not created by this surface, so neither is reached at run time
   void setSpecularEnable(const bool in_enabled, const bool in_hardenState = false);
   void flushPolyQueue();

   //-------------------------------------- Function table mappings
   //
   void clearScreen(DWORD in_color);
   void clearZBuffer();
   void draw3DBegin();
   void draw3DEnd();

   // User-usable versions of the caches, only valid when surface is locked...
   //
   TextureCache* pTextureCache;
   HandleCache*  pHandleCache;

   //-------------------------------------- Function table helper functions...
   //
   bool isDrawing3D() { return draw3DBegun; }
   void setTextureMap(const GFXBitmap* in_pTexture);
   bool isAlphaInverted() { return D3DDevDescVector[deviceMinorId].driverAlphaInverted; }

   // Functions to manipulate the vertex buffer...
   //
   D3DTLVERTEX* getPCurrVertex();
   void         incCurrVertex() { numVerticesEmitted++; }
   void         emitPoly(const bool  in_bitmapOverride = false,
                                 const DWORD in_bitmapKey      = 0);
   void         emitLine();
   void         emitPoint();
   void         emitTwoPassHaze();   // D3D5: the haze pass of a two-pass poly, as OpenGL's
   // D3D5: DrawRect_f as the OpenGL device's; in_centred (release 3): the corners carry the half pixel (-0.5)
   void         emitRect2d(const bool in_centred = false);

   static Int32 getNumDevices();
   static bool  describeDevice(int deviceNumber, GFXDeviceDescriptor *dev);
   static void  getDeviceResolutions(Int32 in_minorDeviceNumber,
                                             Vector<modeDescription>* resVector);
   static Int32 getModeDepth(Int32 in_minorDeviceNumber, Int32 in_width, Int32 in_height);   // D3D5

   void drawSurface(GFXSurface *lpSourceSurface, const RectI *in_subRegion, const Point2I *in_at);
   void drawSurfaceToBitmap(GFXBitmap* io_pBitmap);
   void flip();						   

   void d3d5RestoreLost();   // D3D5: after DDERR_SURFACELOST at Blt/Flip

   // D3D5 release 2 (Alt-Tab, refused devices): "dead" = the card gave no surface; the object only takes the game's calls
   //  and draws nothing (the canvas code uses getSurface() without a test, SimCanvas::surfaceChanged). "lost" = the
   //  surfaces' memory is away and Restore is refused; tried again at every lock and flip.
   bool d3d5Dead;
   bool d3d5Lost;
   bool d3d5InScene;
   bool d3d5NoDraw() const { return d3d5Dead || d3d5Lost; }
   static GFXSurface* d3d5CreateDead(Int32 in_deviceMinorId, Int32 in_width, Int32 in_height);
   void flushTextureCache();
};


inline D3DTLVERTEX* 
Surface::getPCurrVertex()
{
   AssertFatal(numVerticesEmitted < MAX_NUM_VERTICES,
               "Error, too many vertices!");

   return &pD3DTLVertexBuffer[numVerticesEmitted];
}

}; // namespace Direct3D


#ifdef __BORLANDC__
#pragma option -a.
#endif
#ifdef _MSC_VER
#pragma pack(pop)
#endif

#endif // _GD3DSFC_H_