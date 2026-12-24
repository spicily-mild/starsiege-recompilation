//------------------------------------------------------------------------------
// Description Direct3D Surface Implementation
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

// Initialized Direct3D GUIDs
//
#define INITGUID

#include "fn_table.h"
#include "gdmanag.h"
#include "gfxmetrics.h"
#include "console.h"      // D3D5 release 3: $pref::D3D::ShellFullRes

#include "g_bitmap.h"
#include "gD3DSfc.h"
#include "gD3DTxTrans.h"
#include "gD3DTxCache.h"
#include "gD3DHCache.h"


// Size of the vertex queue...
//
#define D3D_SIZEQUEUEBUFFER 4096

// Uncomment to cause GFX to assert the reason a card does not meet
//  minimum requirements
//#define DEBUG_BAD_CARD

// Copied from D3D Examples for debugging...
//
extern char* D3DAppErrorToString(HRESULT error);


namespace Direct3D {

//-------------------------------------- Function Pointer Typedefs
//
typedef HRESULT (WINAPI *DDrawFuncPtr)(GUID FAR *lpGUID,
                                       LPDIRECTDRAW FAR *lplpDD,
                                       IUnknown FAR *pUnkOuter);
typedef HRESULT (WINAPI *DDrawEnumFuncPtr)(LPDDENUMCALLBACK lpCallback,
                                          LPVOID lpContext);


//-------------------------------------- Static Class Members
//
static DDrawFuncPtr     g_lpDirectDrawCreate    = NULL;
static DDrawEnumFuncPtr g_lpDirectDrawEnumerate = NULL;
static HINSTANCE hmodDD = NULL;

bool Surface::initialized = false;

Vector<char *>             Surface::pDDNameVector;
Vector<IDirectDraw2*>      Surface::pDD2Vector;
Vector<IDirect3D2*>        Surface::pD3D2Vector;
Vector<IDirect3DDevice2*>  Surface::pD3DDevice2Vector;

Vector<Surface::D3DDeviceDescriptor> Surface::D3DDevDescVector;

Vector<Vector<modeDescription>*> Surface::DevResVector;

HWND Surface::D3DSurfaceHWnd      = NULL;
bool Surface::cooperativeLevelSet = false;

Int32 Surface::modeWidth  = -1;
Int32 Surface::modeHeight = -1;
Int32 Surface::modeDepth  = -1;

Surface::RenderState Surface::defaultRenderState = {
   NULL,                // textureHandle
   D3DTADDRESS_CLAMP,   // textureAddress
   TRUE,                // texturePerspective;
   FALSE,               // wrapU;
   FALSE,               // wrapV;
   TRUE,                // zEnable;
   D3DFILL_SOLID,       // fillMode;
   D3DSHADE_GOURAUD,    // shadeMode;
   TRUE,                // zWriteEnable;
   FALSE,               // alphaTestEnable;
   D3DFILTER_LINEAR,    // textureMag (not set by defaultRenderState)
   D3DFILTER_LINEAR,    // textureMin (not set by defaultRenderState)
   D3DBLEND_ONE,        // srcBlend;
   D3DBLEND_ZERO,       // destBlend;
   D3DTBLEND_MODULATE,  // textureMapBlend;
   D3DCULL_CCW,         // cullMode;
   D3DCMP_ALWAYS,       // zFunc;
   0,                   // alphaRef;
   D3DCMP_LESSEQUAL,    // alphaFunc;
   FALSE,               // blendEnable
   FALSE,               // fogEnable;
   FALSE,               // zVisible
   D3DRGB(0, 0, 0),     // fogColor;
   FALSE,               // colorKeyEnable;
   FALSE                // alphaBlendEnable;
};                                                  


#define CALLBACK_FUNCTIONS
//------------------------------------------------------------------------------
// NAME 
//    enumDDCallBack(LPGUID lpGUID, LPSTR lpDriverDescription, LPSTR lpDriverName, LPVOID)
//    
// DESCRIPTION 
//    See Surface::enumDDCallBack
//------------------------------------------------------------------------------
BOOL WINAPI
enumDDCallback(LPGUID lpGUID, LPSTR lpDriverDescription, LPSTR lpDriverName, LPVOID)
{
   // Stub callback.  Map to class function
   return Surface::enumDDCallback(lpGUID, lpDriverDescription, lpDriverName);
}


//------------------------------------------------------------------------------
// NAME 
//    enumDDCallBack(LPGUID lpGUID, LPSTR lpDriverDescription, LPSTR lpDriverName, LPVOID)
//    
// DESCRIPTION 
//    See Surface::enumD3DDevCallBack
//------------------------------------------------------------------------------
HRESULT WINAPI
enumD3DCallback(LPGUID lpGUID,
                LPSTR lpDeviceDescription, LPSTR lpDeviceName,
                LPD3DDEVICEDESC lpD3DHWDeviceDesc,
                LPD3DDEVICEDESC lpD3DHELDeviceDesc,
                LPVOID lpUserArg)
{
   // Stub callback.  Map to class function
   return Surface::enumD3DCallback(lpGUID, lpDeviceDescription, lpDeviceName,
                                   lpD3DHWDeviceDesc, lpD3DHELDeviceDesc,
                                   lpUserArg);
}


//------------------------------------------------------------------------------
// NAME 
//    HRESULT WINAPI d3dEnumTexFmtCallback(LPDDSURFACEDESC lpDdsd, LPVOID lpUserArg)
//    
// DESCRIPTION 
//    Passes the texture formats enumerate to the TxTranslatorClassFact.
//    
// ARGUMENTS 
//    lpDdsd    - obv.
//    lpUserArg - NULL
//
//    
// NOTES 
//    Assumes that the caller of EnumTextureFormats has notified
//   TxTranslatorClassFact
//------------------------------------------------------------------------------
HRESULT WINAPI d3dEnumTexFmtCallback(LPDDSURFACEDESC lpDdsd,
                                     LPVOID          /*lpUserArg*/)
{
   TxTranslatorClassFact::addFormat(lpDdsd);

   return D3DENUMRET_OK;
}


DWORD 
Surface::getFreeTextureMemory()
{
   AssertFatal(pDD2Vector[deviceMinorId] != NULL, "No DD2 Interface to query...");

   DDSCAPS ddsCaps;
   ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY;

   DWORD total, free;
   HRESULT result = 
      pDD2Vector[deviceMinorId]->GetAvailableVidMem(&ddsCaps, &total, &free);
   AssertWarn(result == DD_OK, avar("Error getting avail texmem: %s",
                                    D3DAppErrorToString(result)));
   return free;
}


DWORD 
Surface::getTotalSurfaceMemory(const Int32 in_deviceMinorId)
{
   AssertFatal(pDD2Vector[in_deviceMinorId] != NULL, "No DD2 Interface to query...");

   DDSCAPS ddsCaps;
   ddsCaps.dwCaps = DDSCAPS_VIDEOMEMORY;

   DWORD total = 0xffffffff, free = 0;   // D3D5 release 2: a refused call leaves them; no size is ruled out then
   HRESULT result = 
      pDD2Vector[in_deviceMinorId]->GetAvailableVidMem(&ddsCaps, &total, &free);
   AssertWarn(result == DD_OK, avar("Error getting avail texmem: %s",
                                    D3DAppErrorToString(result)));
   return total;
}



Surface::Surface(Int32 in_deviceMinorId)
 : deviceMinorId(in_deviceMinorId),
   pZBuffer(NULL),
   pDDFront(NULL),
   pDDBack(NULL),
   pViewport(NULL),
   _pTextureCache(NULL),
   _pHandleCache(NULL),
   pTextureCache(NULL),
   pHandleCache(NULL),
   pDDPalette(NULL),
   lightMapsEnabled(true),
   polyBegun(false),
   numVerticesEmitted(0),
   pBGMaterial(NULL),
   hBGMaterial(NULL),
   draw3DBegun(false),
   transparencyEnabled(false),
   d3d5AlphaBlend(0.0f),   // D3D5
   d3d5DisplayW(0),        // D3D5
   d3d5DisplayH(0),
   d3d5Scaled(false),      // D3D5 release 3 (menus)
   isFogEnabled(false),
   isZEnabled(false),
   isShadeEnabled(false),
   isWrapEnabled(false),
   constantHaze(0.0f),
   nearClipPlane(0.1f),      //D3D5: OpenGL::Surface's defaults (gOGLSfc.cpp)
   farClipPlane(10000.0f),
   vertexShader(setShadeNone),
   vertexHazer(setHazeNone),
   vertexAlpher(setShadeNone),
   hazeSource(GFX_HAZE_NONE),
   alphaSource(GFX_ALPHA_NONE),
   numQueueVerts(0),
   d3d5Dead(false),        // D3D5 release 2
   d3d5Lost(false),
   d3d5InScene(false)
{
   functionTable = &direct3d_table;

   fillColor.r  = fillColor.g  = fillColor.b  = fillColor.a  = 1.0f;
   shadeColor.r = shadeColor.g = shadeColor.b = shadeColor.a = 1.0f;
   
   hazeColor.r = hazeColor.b = hazeColor.a = 1.0f;
   hazeColor.g = 0.0f;

   // Hard-coded value for number of vertices right now, may want to make this
   //  a little more flexible later...
   //
   pD3DTLQueueBuffer = new D3DTLVERTEX[D3D_SIZEQUEUEBUFFER];
}



Surface::~Surface()
{
   if (pD3DTLQueueBuffer != NULL) {
      delete [] pD3DTLQueueBuffer;
      pD3DTLQueueBuffer = NULL;
   }

   if (pDDPalette != NULL) {
      pDDPalette->Release();
      pDDPalette = NULL;
   }
   pPalette = NULL;

   // D3D5 release 2: the caches themselves. pTextureCache/pHandleCache are NULL while the surface is unlocked, so Dynamix's
   //  delete of those freed nothing and every texture stayed behind at each Alt-Tab. The texture cache goes first: its
   //  textures belong to the device released below, and the handle cache asks it (getTextureCacheAlways) when flushed.
   if (_pTextureCache != NULL) {
      delete _pTextureCache;
      _pTextureCache = NULL;
      pTextureCache = NULL;
   }

   if (_pHandleCache != NULL) {
      delete _pHandleCache;
      _pHandleCache = NULL;
      pHandleCache = NULL;
   }

   if (pBGMaterial != NULL) {
      pBGMaterial->Release();
      pBGMaterial = NULL;
      hBGMaterial = NULL;
      memset(&currBGColor, 0xff, sizeof(PALETTEENTRY));
   }

   if (pViewport != NULL) {
      pViewport->Release();
      pViewport = NULL;
   }

   if (d3d5Dead == false && pD3DDevice2Vector[deviceMinorId] != NULL) {
      pD3DDevice2Vector[deviceMinorId]->Release();
      pD3DDevice2Vector[deviceMinorId] = NULL;
   }
   
   if (pZBuffer) {
      pDDBack->DeleteAttachedSurface(0, pZBuffer);
      pZBuffer->Release();
      pZBuffer = NULL;
   }
   if (pDDBack != NULL) {   // D3D5 release 2: GetAttachedSurface and QueryInterface gave this object its own reference
      pDDBack->Release();
      pDDBack = NULL;
   }
   if (pDDFront != NULL) {
      pDDFront->Release();
      pDDFront = NULL;
   }

}


// D3D5: what reached the device since the last line, written by flip
//  every 10 seconds of 3D: lens flare polys (only LensFlare::render draws ALPHA_TEXTURE with the transparency
//  flag, simPlanet.cpp), additive polys tested but not written in z (explosions and other effects,
//  fxRenderImage.cpp), terrain polys, and DrawPrimitive calls that failed.
struct D3D5Seen {
   DWORD start, flares, effects, others, terrain, failed;
   float flareAlpha, effectNear, effectFar;
   HRESULT lastError;
};
static D3D5Seen s_d3d5Seen;

static void
d3d5CountDraw(const HRESULT in_result)
{
   if (in_result != D3D_OK) {
      s_d3d5Seen.failed++;
      s_d3d5Seen.lastError = in_result;
   }
}

//------------------------------------------------------------------------------
// NAME 
//    void 
//    Surface::flip()
//    
// DESCRIPTION 
//    Obv.
//    
// NOTES 
//    Check into asnyc flip in DX5? DMMNOTE
//------------------------------------------------------------------------------
void 
Surface::flip()
{
   if (d3d5Dead == true) {   // D3D5 release 2: nothing to show
      d3d5AlphaBlend = 0.0f;
      return;
   }
   AssertFatal(pDDFront != NULL, "Error, no flipping surface");
   AssertWarn(lockCount == 0,
              "Flipping locked surface, EndScene likely not called...");

   if (s_d3d5Seen.terrain != 0) {   // D3D5
      const DWORD now = GetTickCount();
      if (s_d3d5Seen.start == 0)
         s_d3d5Seen.start = now;
      else if (now - s_d3d5Seen.start >= 10000) {
         DWORD persp = 0;
         pD3DDevice2Vector[deviceMinorId]->GetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, &persp);
         d3d5Log("10 s: terrain %u, effects %u (1/w x 1000000: %d to %d), other translucent %u, flare %u (alpha %d/1000), failed %u (%s), "
                 "perspective %u", s_d3d5Seen.terrain, s_d3d5Seen.effects,
                 Int32(s_d3d5Seen.effectFar * 1000000.0f), Int32(s_d3d5Seen.effectNear * 1000000.0f),
                 s_d3d5Seen.others, s_d3d5Seen.flares, Int32(s_d3d5Seen.flareAlpha * 1000.0f), s_d3d5Seen.failed,
                 s_d3d5Seen.failed != 0 ? D3DAppErrorToString(s_d3d5Seen.lastError) : "none", persp);
         memset(&s_d3d5Seen, 0, sizeof(s_d3d5Seen));
         s_d3d5Seen.start = now;
      }
   }

   // D3D5: the full-screen tint over the whole frame, as OpenGL::Surface::flip:
   //  SRCALPHA/INVSRCALPHA, untextured, no z, no key, no fog; its own scene (the frame's ended at _unlock)
   if (d3d5AlphaBlend != 0.0f && d3d5Lost == false && pD3DDevice2Vector[deviceMinorId] != NULL &&
       pD3DDevice2Vector[deviceMinorId]->BeginScene() == D3D_OK) {
      set2dPrimitiveState();
      setZEnable(GFX_NO_ZTEST, true);
      const bool inv = isAlphaInverted();
      setRenderState(D3DRENDERSTATE_SRCBLEND,  inv ? D3DBLEND_INVSRCALPHA : D3DBLEND_SRCALPHA);
      setRenderState(D3DRENDERSTATE_DESTBLEND, inv ? D3DBLEND_SRCALPHA    : D3DBLEND_INVSRCALPHA);
      setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
      setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
      float a = d3d5AlphaBlend;
      if (a > 1.0f) a = 1.0f;
      if (a < 0.0f) a = 0.0f;
      if (inv == true)
         a = 1.0f - a;
      D3DCOLOR col = D3DRGBA(d3d5AlphaColor.red, d3d5AlphaColor.green, d3d5AlphaColor.blue, a);
      D3DTLVERTEX quad[4];
      const float xs[4] = { 0.0f, float(getWidth()), float(getWidth()), 0.0f };
      const float ys[4] = { 0.0f, 0.0f, float(getHeight()), float(getHeight()) };
      for (int i = 0; i < 4; i++) {
         quad[i].sx       = D3DVALUE(xs[i]);
         quad[i].sy       = D3DVALUE(ys[i]);
         quad[i].sz       = D3DVALUE(0.0f);
         quad[i].rhw      = D3DVALUE(1.0f);
         quad[i].color    = col;
         quad[i].specular = D3DRGBA(0.0, 0.0, 0.0, 1.0);
         quad[i].tu       = D3DVALUE(0.0f);
         quad[i].tv       = D3DVALUE(0.0f);
      }
      d3d5MapVerts(quad, 4, 0.0f);   // D3D5 release 3
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DVT_TLVERTEX,
                                                      (void*)quad, 4, D3DDP_DONOTCLIP);
      pD3DDevice2Vector[deviceMinorId]->EndScene();
   }
   d3d5AlphaBlend = 0.0f;

   // D3D5: a frame smaller than the display (the shell's 640x480, d3d5SetLogicalSize) is scaled into the
   //  largest centred area of the same aspect (full height on a wide screen), black bars beside it; the back buffer
   //  keeps its content (Blt, no swap)
   if (surfaceWidth != d3d5DisplayW || surfaceHeight != d3d5DisplayH) {
      Int32 dw = d3d5DisplayW, dh = d3d5DisplayH;
      RECT dst, src, bar;
      d3d5CalcArea(&dst);
      Int32 w = dst.right - dst.left, h = dst.bottom - dst.top;
      if (d3d5Scaled == true)   // D3D5 release 3: drawn there at the display's resolution already; copied as it is
         src = dst;
      else
         SetRect(&src, 0, 0, surfaceWidth, surfaceHeight);
      DDBLTFX fx;
      memset(&fx, 0, sizeof(fx));
      fx.dwSize      = sizeof(fx);
      fx.dwFillColor = 0;
      if (dst.left > 0) {
         SetRect(&bar, 0, 0, dst.left, dh);
         pDDFront->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
         SetRect(&bar, dst.right, 0, dw, dh);
         pDDFront->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
      }
      if (dst.top > 0) {
         SetRect(&bar, 0, 0, dw, dst.top);
         pDDFront->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
         SetRect(&bar, 0, dst.bottom, dw, dh);
         pDDFront->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
      }
      HRESULT bltResult = pDDFront->Blt(&dst, pDDBack, &src, DDBLT_WAIT, NULL);
      if (bltResult == DDERR_SURFACELOST)
         d3d5RestoreLost();   // D3D5
      static bool s_logged = false;
      if (!s_logged || bltResult != DD_OK) {
         d3d5Log("flip: frame %d x %d scaled to %d x %d at %d,%d of %d x %d: %s", surfaceWidth, surfaceHeight,
                 w, h, dst.left, dst.top, dw, dh, bltResult == DD_OK ? "ok" : D3DAppErrorToString(bltResult));
         s_logged = (bltResult == DD_OK);
      }
      return;
   }

   HRESULT result = pDDFront->Flip(NULL, DDFLIP_WAIT);
   if (result == DDERR_SURFACELOST)
      d3d5RestoreLost();   // D3D5
   AssertWarn(result == DD_OK, "Error flipping surface!");
}

// D3D5: the surfaces' memory was lost (another program took the screen).  Dynamix restores them only when
//  BeginScene reports it (_lock); dxwrapper and dgVoodoo2 report it at Blt/Flip instead, and every later frame then
//  failed.  Restore refuses while the screen is still away; the next flip tries again.
void
Surface::d3d5RestoreLost()
{
   if (d3d5Dead == true)
      return;
   if (pDDFront->Restore() != DD_OK) {
      d3d5Lost = true;   // D3D5 release 2: no texture is loaded and nothing drawn until it succeeds
      return;
   }
   d3d5Lost = false;
   HRESULT back = pDDBack->Restore();   // the back buffer belongs to the flip chain: an error here is no failure
   HRESULT z    = pZBuffer->Restore();
   flushTextureCache();
   d3d5Log("lost surfaces restored (back %s, z %s)", back == DD_OK ? "ok" : D3DAppErrorToString(back),
           z == DD_OK ? "ok" : D3DAppErrorToString(z));
}

// D3D5: menus; its own function since release 3: the largest centred area of the display with the frame's aspect
void
Surface::d3d5CalcArea(RECT* out_area) const
{
   Int32 dw = d3d5DisplayW, dh = d3d5DisplayH;
   Int32 w  = dw, h = (dw * surfaceHeight) / surfaceWidth;
   if (h > dh) {
      h = dh;
      w = (dh * surfaceWidth) / surfaceHeight;
   }
   SetRect(out_area, (dw - w) / 2, (dh - h) / 2, (dw - w) / 2 + w, (dh - h) / 2 + h);
}

// D3D5 release 3 (menus): the vertices from the shell's units to the display's pixels. in_add: 0.5 for corners that carry
//  the half pixel, -0.5 (bitmaps), 0 for plain edges. Not rounded to whole pixels: a clipped redraw would then pick other
//  texels than the full draw did.
void
Surface::d3d5MapVerts(D3DTLVERTEX* io_pVerts, const Int32 in_num, const float in_add) const
{
   if (d3d5Scaled == false)
      return;
   for (Int32 i = 0; i < in_num; i++) {
      io_pVerts[i].sx = D3DVALUE((io_pVerts[i].sx + in_add) * d3d5ScaleX + d3d5OriginX);
      io_pVerts[i].sy = D3DVALUE((io_pVerts[i].sy + in_add) * d3d5ScaleY + d3d5OriginY);
   }
}

// D3D5: the size the game draws at (getWidth/getHeight, viewport, clip rect) on a flip chain of the
//  display's size; a size other than the display's is scaled at flip.  GFXD3DDevice::setResolution calls it with the
//  shell's 640x480 while the display mode stays the desktop size, and with the display size again for the game.
void
Surface::d3d5SetLogicalSize(Int32 in_width, Int32 in_height)
{
   if (in_width <= 0 || in_height <= 0 || in_width > d3d5DisplayW || in_height > d3d5DisplayH) {
      in_width  = d3d5DisplayW;
      in_height = d3d5DisplayH;
   }
   if (in_width == surfaceWidth && in_height == surfaceHeight)
      return;
   surfaceWidth  = in_width;
   surfaceHeight = in_height;

   // D3D5 release 3 (menus): $pref::D3D::ShellFullRes, read when the size changes (back from a mission, a new surface);
   //  false = release 2: drawn at 640x480, stretched at flip
   d3d5Scaled = (in_width != d3d5DisplayW || in_height != d3d5DisplayH) &&
                (Console == NULL || Console->getBoolVariable("$pref::D3D::ShellFullRes", true));
   if (d3d5Scaled == true) {
      d3d5CalcArea(&d3d5Area);
      d3d5ScaleX  = float(d3d5Area.right  - d3d5Area.left) / float(in_width);
      d3d5ScaleY  = float(d3d5Area.bottom - d3d5Area.top)  / float(in_height);
      d3d5OriginX = float(d3d5Area.left) - 0.5f - 1.0f / 64.0f;
      d3d5OriginY = float(d3d5Area.top)  - 0.5f - 1.0f / 64.0f;
   }
   const Int32 viewWidth  = d3d5Scaled ? d3d5DisplayW : in_width;
   const Int32 viewHeight = d3d5Scaled ? d3d5DisplayH : in_height;

   D3DVIEWPORT2 vp;
   memset(&vp, 0, sizeof(vp));
   vp.dwSize       = sizeof(D3DVIEWPORT2);
   vp.dwX          = 0;
   vp.dwY          = 0;
   vp.dwWidth      = viewWidth;
   vp.dwHeight     = viewHeight;
   vp.dvClipX      = 0.0f;
   vp.dvClipY      = 0.0f;
   vp.dvClipWidth  = D3DVALUE(viewWidth);
   vp.dvClipHeight = D3DVALUE(viewHeight);
   vp.dvMinZ       = D3DVALUE(0.0f);
   vp.dvMaxZ       = D3DVALUE(1.0f);
   HRESULT result = (pViewport != NULL) ? pViewport->SetViewport2(&vp) : DDERR_GENERIC;
   d3d5Log("logical size %d x %d on a %d x %d display%s%s", in_width, in_height, d3d5DisplayW, d3d5DisplayH,
           d3d5Scaled ? ", drawn at the display's resolution" : "",
           result == D3D_OK ? "" : ": SetViewport2 FAILED");

   // the whole back buffer black once, so nothing of the larger frame stays beside a smaller one
   DDBLTFX fx;
   memset(&fx, 0, sizeof(fx));
   fx.dwSize      = sizeof(fx);
   fx.dwFillColor = 0;
   if (pDDBack != NULL)
      pDDBack->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
   clearZBuffer();

   RectI clipRect;
   clipRect.upperL.x = 0; clipRect.upperL.y = 0;
   clipRect.lowerR.x = in_width;
   clipRect.lowerR.y = in_height;
   setClipRect(&clipRect);
}

// D3D5: as OpenGL::Surface::setSurfaceAlphaBlend (stored; drawn at flip)
void
Surface::setSurfaceAlphaBlend(ColorF *color, float alpha)
{
   if (color != NULL)
      d3d5AlphaColor = *color;
   d3d5AlphaBlend = alpha;
}


//------------------------------------------------------------------------------
// NAME 
//    Bool Surface::_setPalette(GFXPalette *lpPalette, Int32, Int32, bool)
//    
// DESCRIPTION 
//    Sets the palette on the surface
//    
// NOTES 
//    The most important part here is the notification to the texture cache,
//   which filters down to the texture translators.  The surface object really
//   doesn't "care" what the palette is, except for clears, and setting the
//   haze color...
//------------------------------------------------------------------------------
Bool 
Surface::_setPalette(GFXPalette *lpPalette, Int32, Int32, bool)
{
   if (!lpPalette)
      return true;

   if (d3d5Dead == true) {   // D3D5 release 2: kept for the next surface (the canvas asks getPalette())
      pPalette = lpPalette;
      return true;
   }

   AssertFatal(pDD2Vector[deviceMinorId] != NULL, "Error, no DD2 Device...");

   // Create a directdraw palette...
   //
   IDirectDrawPalette* pTempDDPalette = NULL;
   HRESULT result = pDD2Vector[deviceMinorId]->CreatePalette(DDPCAPS_8BIT,
                                                             lpPalette->palette[0].color,   //D3D5: sub-palette 0 = the master colours
                                                             &pTempDDPalette,
                                                             NULL);
   AssertWarn(result == DD_OK, "Unable to create a DD palette object...");
#if 0 //D3D5 release 2: the surface stayed without the game's palette and the next clear read through NULL. Only an 8-bit
      // texture format needs the DirectDraw palette; everything else reads the colours from lpPalette.
   if (result != DD_OK)
      return false;
#else
   if (result != DD_OK)
      pTempDDPalette = NULL;
#endif

   // Release any old palettes lying around...
   //
   if (pDDPalette != NULL)
      pDDPalette->Release();

   pDDPalette = pTempDDPalette;
   pPalette   = lpPalette;

   // Let the texture cache know that the palette has changed...
   //
   TextureMunger::setGammaMap(gamma);   // D3D5: this surface's gamma, before the tables are built
   if (_pTextureCache != NULL)
      _pTextureCache->setPalette(lpPalette, pDDPalette);

   ColorF hazeColor;
   //D3D5: the master colours are sub-palette 0 (GFXPalette::palette[0]), as the OpenGL device reads them
   PALETTEENTRY* pHaze = &lpPalette->palette[0].color[lpPalette->hazeColor & 0xff];
   hazeColor.red   = float(pHaze->peRed)   / 255.0f;
   hazeColor.green = float(pHaze->peGreen) / 255.0f;
   hazeColor.blue  = float(pHaze->peBlue)  / 255.0f;
   setHazeColor(&hazeColor);

   return true;
}


//------------------------------------------------------------------------------
// NAME 
//    void 
//    Surface::_lock()
//    void 
//    Surface::_unlock()
//    
// DESCRIPTION 
//    Locks the surface, and validates the texture and handle cache members
//    
// NOTES 
//------------------------------------------------------------------------------
void 
//D3D5: GFXSurface::_lock takes the lock mode now (was _lock()); a double lock is not supported, as in OpenGL
Surface::_lock(const GFXLockMode in_lockMode)
{
   AssertFatal(in_lockMode == GFX_NORMALLOCK, "Double lock not supported in D3D mode");   //D3D5
   AssertFatal(pD3DDevice2Vector[deviceMinorId] != NULL,
               "Direct3D::Surface::_lock no device");
   AssertFatal(_pTextureCache != NULL, "Error, no texture cache...");
   AssertFatal(_pHandleCache != NULL, "Error, no handle cache...");

   // Since the lock count is incremented BEFORE GFXSurface::lock calls this
   //  member, we must check this against 1.
   //
   if (lockCount == 1) {
      // Since we draw ALL prims as polys, we need to begin the scene here...
      //
#if 0 //D3D5 release 2: a refused Restore was not looked at, and the frame was drawn on lost surfaces
      HRESULT result = pD3DDevice2Vector[deviceMinorId]->BeginScene();
      if (result == DDERR_SURFACELOST) {
         AssertWarn(result == D3D_OK, avar("BeginScene try1: %s", D3DAppErrorToString(result)));
         pDDFront->Restore();
         pDDBack->Restore();
         pZBuffer->Restore();
         flushTextureCache();
         result = pD3DDevice2Vector[deviceMinorId]->BeginScene();
      }
      AssertWarn(result == D3D_OK, avar("BeginScene: %s", D3DAppErrorToString(result)));
#else
      if (d3d5Lost == true)
         d3d5RestoreLost();
      HRESULT result = DDERR_SURFACELOST;
      if (d3d5NoDraw() == false) {
         result = pD3DDevice2Vector[deviceMinorId]->BeginScene();
         if (result == DDERR_SURFACELOST) {
            d3d5RestoreLost();
            if (d3d5Lost == false) {
               result = pD3DDevice2Vector[deviceMinorId]->BeginScene();
               if (result == DDERR_SURFACELOST)
                  d3d5Lost = true;
            }
         }
      }
      // any answer but "lost" is drawn on and ended, as before: a scene the device still held open is closed by that
      d3d5InScene = (result != DDERR_SURFACELOST);
#endif
   }

   pTextureCache = _pTextureCache;
   pHandleCache  = _pHandleCache;
}


void 
Surface::_unlock()
{
   AssertFatal(pD3DDevice2Vector[deviceMinorId] != NULL,
               "Direct3D::Surface::_lock no device");

   // As above, this member is affected BEFORE this function is called, so here
   //  we check agaist 0...
   //
   if (lockCount == 0) {
      if (d3d5InScene == true) {   // D3D5 release 2: only the scene _lock began
         HRESULT result = pD3DDevice2Vector[deviceMinorId]->EndScene();
         AssertWarn(result == D3D_OK, avar("EndScene: %s", D3DAppErrorToString(result)));
         d3d5InScene = false;
      }

      pTextureCache = NULL;
      pHandleCache  = NULL;
   }
}


//========================================================================
//
// init()
//
// Description:
//    Allocates Direct3D structures, but does not switch video modes.
//    Note that ALL possible HW D3D Devices are enumerated, so they can
//    be properly represented to the Device Manager
//
// Arguments:
//    hWnd - Window handle of the calling process
//
// Notes:
//    GOTO's are used here to handle the problem of error handling in the
//     progressive initialization of the D3D Libs without duplicating code.
//     Arg. DMM 6/4/97
//========================================================================
bool 
Surface::init(HWND hWnd)
{ 
   HRESULT result;
   int i;
   
   if (initialized == true) {
      AssertWarn(0, "Attempted to re-init Direct3D::Surface");
      return true;
   }

   AssertFatal(hWnd, "Error: bad hwnd passed to Direct3D::Surface::init()");
   D3DSurfaceHWnd = hWnd;
   
   // Load the DirectX DLL, set the pointer to the DirectDrawEnumerate Function
   //
   hmodDD = LoadLibrary("DDRAW.DLL");
   AssertWarn( hmodDD, "GFXDDSurface::init: DDraw LoadLibrary Failed.");

   g_lpDirectDrawCreate =
         (DDrawFuncPtr)GetProcAddress(hmodDD, "DirectDrawCreate");
   g_lpDirectDrawEnumerate =
         (DDrawEnumFuncPtr)GetProcAddress(hmodDD, "DirectDrawEnumerateA");
   AssertWarn(g_lpDirectDrawEnumerate, "GFXDDSurface::init: DDraw GetProcAddress Failed for DDEnum.");
   AssertWarn(g_lpDirectDrawCreate, "GFXDDSurface::init: DDraw GetProcAddress Failed for DDCreate.");

   if (!g_lpDirectDrawEnumerate || !g_lpDirectDrawCreate)
         goto ErrorLibraryLoaded;
	
   result = (g_lpDirectDrawEnumerate)(Direct3D::enumDDCallback, NULL);  //call to function pointer
	AssertWarn(result == DD_OK, avar("GFXDDSurface::init: %s",
	                                 D3DAppErrorToString(result)));
	if ( result != DD_OK ) {
      // It is possible that some DD objects were created in the above call,
      //  so we cannot assume they are NULL...
      goto ErrorDDInitialized;
   }

   // Now we need to get the IDirect3D2 interface, and find the first hardware
   //  device attached to each.  First make sure the D3D Vectors are set to
   //  the proper size...
   //
   pD3D2Vector.setSize(pDD2Vector.size());
   D3DDevDescVector.setSize(pDD2Vector.size());
   
   for (i = 0; i < pDD2Vector.size(); i++) {
      IDirect3D2* pD3D2 = NULL;
      
      result = pDD2Vector[i]->QueryInterface(IID_IDirect3D2, (LPVOID *)&pD3D2);
      AssertWarn(result == S_OK, "Error Query for IDirect3D2 failed");
      // We'd _like_ to have the interface, but we need to handle correctly
      //  the case in which multiple DD interfaces are present, but only
      //  one has a Direct3D extension, so we'll push back whatever we get
      //  from the above, and handle NULL cases down the line when we are
      //  asked to enumerate possible D3D devices.
      //
      pD3D2Vector[i] = pD3D2;
      
      //  Now, if we were successful above, enumerate the devices attached
      // to this interface, passing the location of the D3DDeviceDescriptor
      // to be filled in...
      //
      D3DDevDescVector[i].valid   = false;
      D3DDevDescVector[i].devName = pDDNameVector[i];
      if (pD3D2Vector[i] != NULL) {
         result = pD3D2Vector[i]->EnumDevices(Direct3D::enumD3DCallback,
                                              &(D3DDevDescVector[i]));
         AssertWarn(result == D3D_OK,
                    avar("Error enumerating devices in Direct3D::Surface::init(): %s",
                         D3DAppErrorToString(result)));
      }
      
      // If we found a valid device, get rid of the superfluous copy of the name
      //
      if (D3DDevDescVector[i].valid == true)
         pDDNameVector[i] = NULL;
      else
         D3DDevDescVector[i].devName = NULL;   // D3D5 release 2: the name is pDDNameVector's alone; free() deleted it twice
   }

   // Should be done.  At this point, the following structures should be
   //  successfully initialized:
   //   pDD2Vector,
   //   pD3D2Vector,
   //   D3DDevDescVector
   // Note that the pD3DDevice2Vector is NOT initialized, but we need place-
   //  holder elements so we can map 1 to 1 with the pDD2Vector, so we simply
   //  set the size before returning, and set all elements to NULL.  We need
   //  also the Resolution Vectors...
   //
   pD3DDevice2Vector.setSize(pDD2Vector.size());
   for (i = 0; i < pD3DDevice2Vector.size(); i++)
      pD3DDevice2Vector[i] = NULL;
   
   DevResVector.setSize(pDD2Vector.size());
   for (i = 0; i < DevResVector.size(); i++)
      DevResVector[i] = new Vector<modeDescription>;
   
   initialized = true;
   return true;

//-------------------------------------- ERROR HANDLERS
// Error target after pDD2Vector could potentially
//  contain IDirectDraw2 pointers
ErrorDDInitialized:
   int j;
   for (j = 0; j < pDD2Vector.size(); j++) {
      if (pDD2Vector[j] != NULL)
         pDD2Vector[j]->Release();
      pDD2Vector[j] = NULL;
   }
   pDD2Vector.clear();
   for (j = 0; j < pDDNameVector.size(); j++)   // D3D5 release 2
      delete [] pDDNameVector[j];
   pDDNameVector.clear();

// Error target after DDRAW.DLL is loaded
ErrorLibraryLoaded:
   if ( hmodDD )
      FreeLibrary( hmodDD );
      
   D3DSurfaceHWnd = NULL;
   
   return false;
}


//------------------------------------------------------------------------------
// NAME 
//    Surface::free()
//    
// DESCRIPTION 
//    Frees all DirectX Interface objects associated with this class
//    
// ARGUMENTS 
//    -
//    
// RETURNS 
//    -
//    
// NOTES 
//    We assume that all screens, and therefore all initialized devices in
//     pD3DDevice2Vector have been destroyed and free'd before this function
//     is called.
//------------------------------------------------------------------------------
void 
Surface::free()
{
   int i;

   // We need to Release() our DirectX object in the reverse order that
   //  we created them...

   // These should all be NULL at this point.
   pD3DDevice2Vector.clear();
   
   for (i = 0; i < DevResVector.size(); i++) {
      DevResVector[i]->clear();
      delete DevResVector[i];
      DevResVector[i] = NULL;
   }
   DevResVector.clear();
   
   for (i = 0; i < D3DDevDescVector.size(); i++) {
      Surface::D3DDeviceDescriptor* pDesc = &D3DDevDescVector[i];

      if (pDesc->devName != NULL) {
         AssertFatal(pDesc->valid == true,
                     "Deleting name from invalid device descriptor");
         delete [] pDesc->devName;
      }
      pDesc->devName = NULL;
      pDesc->valid   = false;
   }
   D3DDevDescVector.clear();
   
   for (i = 0; i < pD3D2Vector.size(); i++) {
      if (pD3D2Vector[i] != NULL)
         pD3D2Vector[i]->Release();
      pD3D2Vector[i] = NULL;
   }
   pD3D2Vector.clear();
   
   for (i = 0; i < pDD2Vector.size(); i++) {
      if (pDD2Vector[i] != NULL)
         pDD2Vector[i]->Release();
      pDD2Vector[i] = NULL;   
   }
   pDD2Vector.clear();
   
   for (i = 0; i < pDDNameVector.size(); i++) {
      if (pDDNameVector[i] != NULL) {
         delete [] pDDNameVector[i];
         pDDNameVector[i] = NULL;
      }
   }
   pDDNameVector.clear();

   // ...NULL our function pointers, and release DDRAW.DLL
   //
   g_lpDirectDrawCreate    = NULL;
   g_lpDirectDrawEnumerate = NULL;
   
   if (hmodDD)
      FreeLibrary(hmodDD);
   hmodDD = NULL;
   
   initialized = false;
}


//------------------------------------------------------------------------------
// NAME 
//    void Surface::restoreDisplayMode()
//    
// DESCRIPTION 
//    
//    
// ARGUMENTS 
//    
//    
// RETURNS 
//    
//    
// NOTES 
//    
//------------------------------------------------------------------------------
void 
Surface::restoreDisplayMode(HWND in_hWnd, Int32 in_deviceMinorId)
{
   AssertFatal(pDD2Vector[in_deviceMinorId] != NULL,
               "Bad device minorId passed to D3D::Surface::restoreDisplayMode");
   HRESULT result;
   result = pDD2Vector[in_deviceMinorId]->SetCooperativeLevel(in_hWnd, DDSCL_NORMAL);
   AssertWarn(result == DD_OK, avar("Error restoring display mode: %s",
                                    D3DAppErrorToString(result)));
}


//------------------------------------------------------------------------------
// NAME 
//    GFXSurface* Surface::create()
//    
// DESCRIPTION 
//    Creates a Direct3D Surface and returns it.  Note that this will fail
//   unless the Display mode has been set to in_width x in_height x 16
//    
// ARGUMENTS 
//    hWnd      - Window handle to call SetCooperativeLevel on
//    in_width  - width of display
//    in_height - height ""
//    minorDeviceNumber - Device number to create screen from...
//    
// RETURNS 
//    Surface ptr.
//    
// NOTES 
//------------------------------------------------------------------------------
GFXSurface*                                                                           
Surface::create(HWND hWnd, Int32 in_width, Int32 in_height, Int32 deviceMinorId)              
{                                                                                             
   // Make sure this is a valid device                                                        
   //                                                                                         
   if (pD3D2Vector[deviceMinorId] == NULL) {                                                  
      AssertWarn(0, "Error, Attempted to allocate an invalid minor device surface");          
      return NULL;                                                                            
   }                                                                                          
                                                                                              
   // make sure nothing else is using the device...                                           
   //
   if (pD3DDevice2Vector[deviceMinorId] != NULL) {
      AssertWarn(0, "Error, attempted to create a surface on a device already in use");
      return NULL;
   }
   
   // Set Exclusive mode on this hWnd
   HRESULT result;
   result = pDD2Vector[deviceMinorId]->SetCooperativeLevel(hWnd,
                                                           DDSCL_ALLOWMODEX  |
                                                           DDSCL_ALLOWREBOOT |
                                                           DDSCL_EXCLUSIVE   |
                                                           DDSCL_FULLSCREEN  |
                                                           DDSCL_NOWINDOWCHANGES);
   AssertWarn(result == DD_OK, "Warning, SetCooperativeLevel Error in Direct3D::Surface::create");
   if (result != DD_OK && result != DDERR_EXCLUSIVEMODEALREADYSET) {
      AssertWarn(0, "Could Not set exclusive mode in Direct3D::Surface::create()");
      return NULL;
   }
   
   Surface *pRetSurf = new Surface(deviceMinorId);
   
   // Find the modeDescription for this video mode
   //
   Int32 modeNumber = -1;
   for (int i = 0; i < (DevResVector[deviceMinorId])->size(); i++) {
      if ((*DevResVector[deviceMinorId])[i].res.x == in_width &&
          (*DevResVector[deviceMinorId])[i].res.y == in_height) {
         modeNumber = i;
         break;
      }
   }
   AssertWarn(modeNumber != -1,
              avar("Error, could not match mode (%d x %d)", in_width, in_height));
   if (modeNumber == -1) {
      delete pRetSurf;
      return NULL;
   }

   // Create a description of the Surface:
   DDSURFACEDESC ddsd;
   memset(&ddsd, 0, sizeof(DDSURFACEDESC));
   ddsd.dwSize  = sizeof(DDSURFACEDESC);
   ddsd.dwFlags = DDSD_BACKBUFFERCOUNT |
                  DDSD_CAPS;

   ddsd.dwWidth  = in_width;
   ddsd.dwHeight = in_height;
   ddsd.dwBackBufferCount = 1;

   ddsd.ddsCaps.dwCaps  = DDSCAPS_PRIMARYSURFACE |
                          DDSCAPS_VIDEOMEMORY    |
                          DDSCAPS_COMPLEX        |
                          DDSCAPS_FLIP           |
                          DDSCAPS_3DDEVICE;

   // Create the Surface.  We need IDirectDrawSurface3 Interfaces for both
   //  the front and back surface. (DirectX v5+)
   //
   IDirectDrawSurface* pTempSurface     = NULL;
   IDirectDrawSurface* pTempBackSurface = NULL;
   result = pDD2Vector[deviceMinorId]->CreateSurface(&ddsd,
                                                     &pTempSurface,
                                                     NULL);
   AssertWarn(result == DD_OK, D3DAppErrorToString(result));
   if (result != DD_OK) {
      AssertWarn(0, avar("Unable to create Flipping structure for Direct3D:Surface. (%d x %d) Error: %u",
                         in_width, in_height, result));
      delete pRetSurf;
      return NULL;
   }
   result = pTempSurface->QueryInterface(IID_IDirectDrawSurface2,
                                         (LPVOID *)&pRetSurf->pDDFront);
   if (result != S_OK) {
      AssertWarn(0, "Unable to create IDirectDrawSurface3 Interface");
      pTempSurface->Release();
      
      delete pRetSurf;
      return NULL;
   }
   
   // Get the back buffer
   DDSCAPS ddsCaps;
   ddsCaps.dwCaps = DDSCAPS_BACKBUFFER;
   
   result = pTempSurface->GetAttachedSurface(&ddsCaps, &pTempBackSurface);
   if (result != DD_OK) {
      AssertWarn(0, "Unable to obtain back buffer from DirectDraw Surface");
      pTempSurface->Release();

      delete pRetSurf;
      return NULL;
   }
   result = pTempBackSurface->QueryInterface(IID_IDirectDrawSurface2,
                                             (LPVOID *)&pRetSurf->pDDBack);
   if (result != S_OK) {
      AssertWarn(0, "Unable to create IDirectDrawSurface3 Interface");
      pTempSurface->Release();
      pTempBackSurface->Release();
      
      delete pRetSurf;
      return NULL;
   }
   
   // Since QueryInterface, if successful, increases an objects ref. count,
   //  we can Release() our TempSurfaces, and they will be deallocated when
   //  the surface releases the pDDSurface3 objects...
   //
   pTempSurface->Release();
   pTempBackSurface->Release();
   pTempSurface = pTempBackSurface = NULL;
   

   // Ok, now we need the ZBuffer...
   //
   IDirectDrawSurface* pTempZBuf = NULL;
   memset(&ddsd, 0, sizeof(DDSURFACEDESC));
   ddsd.dwSize  = sizeof(DDSURFACEDESC);
   ddsd.dwFlags = DDSD_WIDTH | DDSD_HEIGHT |
                  DDSD_ZBUFFERBITDEPTH     |
                  DDSD_CAPS;

   ddsd.dwWidth  = in_width;
   ddsd.dwHeight = in_height;

   DWORD ddEncDepth =
         D3DDevDescVector[deviceMinorId].devDesc.dwDeviceZBufferBitDepth;

   if ((ddEncDepth & DDBD_32) != 0) {
      ddsd.dwZBufferBitDepth = 32;
   } else if ((ddEncDepth & DDBD_24) != 0) {
      ddsd.dwZBufferBitDepth = 24;
   } else if ((ddEncDepth & DDBD_16) != 0) {
      ddsd.dwZBufferBitDepth = 16;
   } else {
      AssertWarn(0, "Unsupported ZBuffer bit depth");

      delete pRetSurf;
      return NULL;
   }

   ddsd.ddsCaps.dwCaps  = DDSCAPS_ZBUFFER |
                          DDSCAPS_VIDEOMEMORY;
   result = pDD2Vector[deviceMinorId]->CreateSurface(&ddsd,
                                                     &pTempZBuf,
                                                     NULL);
   AssertWarn(result == DD_OK,
              avar("Error creating ZBuffer in Direct3D::Surface::create(): %s",
                   D3DAppErrorToString(result)));
   if (result != DD_OK) {
      delete pRetSurf;
      return NULL;
   }
   
   // Get the IDirectDraw3 version of the ZBuffer interface, and attach it to
   //  the back buffer...
   //
   result = pTempZBuf->QueryInterface(IID_IDirectDrawSurface2,
                                      (LPVOID *)&pRetSurf->pZBuffer);
   AssertWarn(result == DD_OK, avar("Error creating ZBuffer in Direct3D::Surface::create(): %s",
                                    D3DAppErrorToString(result)));
   if (result != DD_OK) {
      pTempZBuf->Release();

      delete pRetSurf;
      return NULL;
   }
   // As before, we can safely release the pTempZBuf
   //
   pTempZBuf->Release();

   result = pRetSurf->pDDBack->AddAttachedSurface(pRetSurf->pZBuffer);
   AssertWarn(result == DD_OK, avar("Error creating ZBuffer in Direct3D::Surface::create(): %s",
                                    D3DAppErrorToString(result)));
   if (result != DD_OK) {
      delete pRetSurf;
      return NULL;
   }


   // Since we were successful in creating all the surfaces that we need, we
   //  can set up some of the return surface's variables...
   //
   DDSURFACEDESC strideDDSD;
   strideDDSD.dwSize = sizeof(DDSURFACEDESC);
   pRetSurf->pDDBack->GetSurfaceDesc(&strideDDSD);
   pRetSurf->surfaceWidth  = in_width;
   pRetSurf->surfaceHeight = in_height;
   pRetSurf->d3d5DisplayW  = in_width;    // D3D5
   pRetSurf->d3d5DisplayH  = in_height;
   pRetSurf->surfaceStride = strideDDSD.lPitch;

   // Ok, now that we have our front, back, and Z- buffers, we need to
   //  attach the desired IDirect3DDevice interface to them.  This involves:
   //   Querying the Surface for the Device
   //   Enumerating the supported texture formats, and getting a translator
   //   
   //
   GUID devGUID = D3DDevDescVector[deviceMinorId].deviceGUID;

   // We need a IDirect3DDevice2 interface for the drawprim methods,
   //  which we obtain, God knows why, from a completely different place than
   //  we used to get the IDirect3DDevice interface...
   //
   IDirectDrawSurface* pTSurface;
   result = pRetSurf->pDDBack->QueryInterface(IID_IDirectDrawSurface,
                                              (LPVOID*)&pTSurface);
   if (result != S_OK) {
      delete pRetSurf;
      return NULL;
   }

   IDirect3DDevice2* pTempDevice2 = NULL;
   result = pD3D2Vector[deviceMinorId]->CreateDevice(devGUID,
                                                     pTSurface,
                                                     &pTempDevice2);
   pTSurface->Release();   // D3D5 release 2: QueryInterface's reference; the back buffer was never given back
   if (result != S_OK) {
      delete pRetSurf;
      return NULL;
   }
   pD3DDevice2Vector[deviceMinorId] = pTempDevice2;

   // Ok, we have the device, start a texture enumeration so we can
   //  retreive the optimal texture format and translator...
   //
   AssertFatal(pD3DDevice2Vector[deviceMinorId] != NULL, "Bogus!");
   TxTranslatorClassFact::beginTextureEnum();
   pD3DDevice2Vector[deviceMinorId]->EnumTextureFormats(d3dEnumTexFmtCallback,
                                                       NULL);
   TxTranslatorClassFact::endTextureEnum();

   // Create the TextureTranslator and TextureCache this surface will use
   //
   TextureTranslator* pTexTranslator =
         TxTranslatorClassFact::getBestTranslator(D3DDevDescVector[deviceMinorId].driverAlphaInverted,
                                                  D3DDevDescVector[deviceMinorId].driverAlphaCmp,
                                                  D3DDevDescVector[deviceMinorId].canDoColorKey,
                                                  D3DDevDescVector[deviceMinorId].colorLightMaps,
                                                  D3DDevDescVector[deviceMinorId].lightMapInverted,
                                                  D3DDevDescVector[deviceMinorId].lightMapMode);
   if (pTexTranslator == NULL) {
      AssertWarn(0, "Unable to get texture translator!");

      delete pRetSurf;
      return NULL;
   }

   HandleCache* pHandleCache = new HandleCache(4096, pRetSurf);
   pRetSurf->_pHandleCache   = pHandleCache;
   
   TextureCache* pTextureCache = new TextureCache(4096, pTexTranslator);
   pRetSurf->_pTextureCache    = pTextureCache;

   // With texture translator in hand, we need now to set up the viewport
   //  for D3D.  Since it has a nicer form, we use the IDirect3DViewport2
   //  interface...
   //
   D3DVIEWPORT2 d3dViewport2;
   
   result = pD3D2Vector[deviceMinorId]->CreateViewport(&pRetSurf->pViewport, NULL);
   AssertWarn(result == D3D_OK, "Could not create viewport");
   if (result != D3D_OK) {
      delete pRetSurf;
      return NULL;
   }
   result = pD3DDevice2Vector[deviceMinorId]->AddViewport(pRetSurf->pViewport);
   AssertWarn(result == D3D_OK, "Could not attach viewport to device");
   if (result != D3D_OK) {
      delete pRetSurf;
      return NULL;
   }

   // Set up the viewport parameters...
   //
   d3dViewport2.dwSize       = sizeof(D3DVIEWPORT2);
   d3dViewport2.dwX          = 0;
   d3dViewport2.dwY          = 0;
   d3dViewport2.dwWidth      = in_width;
   d3dViewport2.dwHeight     = in_height;
   d3dViewport2.dvClipX      = 0.0f;
   d3dViewport2.dvClipY      = 0.0f;
   d3dViewport2.dvClipWidth  = D3DVALUE(in_width);
   d3dViewport2.dvClipHeight = D3DVALUE(in_height);
   d3dViewport2.dvMinZ       = D3DVALUE(0.0f);
   d3dViewport2.dvMaxZ       = D3DVALUE(1.0f);
   
   result = pRetSurf->pViewport->SetViewport2(&d3dViewport2);
   AssertWarn(result == D3D_OK, "Could not set viewport2 params");
   if (result != D3D_OK) {
      delete pRetSurf;
      return NULL;
   }

   // and make it the current viewport for the device...
   //
   result = pD3DDevice2Vector[deviceMinorId]->SetCurrentViewport(pRetSurf->pViewport);
   AssertWarn(result == D3D_OK, "Could not make viewport2 ccurrent on the device");
   if (result != D3D_OK) {
      delete pRetSurf;
      return NULL;
   }

   // Get the renderstate for the surface...
   //
   pRetSurf->setDefaultRenderState();
   pRetSurf->refreshRenderState();

   // For some reason, on at least the 3dfx, if the zbuffer is not cleared
   //  before the first poly is rendered, Bad Things can happen...
   // 
   pRetSurf->clearZBuffer();

   // Set up the clipping rect...
   //
   RectI clipRect;
   clipRect.upperL.x = 0; clipRect.upperL.y = 0;
   clipRect.lowerR.x = in_width;
   clipRect.lowerR.y = in_height;
   pRetSurf->setClipRect(&clipRect);

   // Done and successful!
   //
   return pRetSurf;
}

// D3D5 release 2: stands in when the card refuses the display mode or any part of the surface (renderer chosen, Alt-Enter,
//  back from Alt-Tab). The stock canvas writes the gamma through getSurface() without a test (0x59b9d3) and ended the
//  game there. The next enable (Alt-Tab again, another renderer or size) deletes it and asks the card again.
GFXSurface*
Surface::d3d5CreateDead(Int32 in_deviceMinorId, Int32 in_width, Int32 in_height)
{
   Surface* pDead = new Surface(in_deviceMinorId);
   pDead->d3d5Dead      = true;
   pDead->surfaceWidth  = pDead->d3d5DisplayW = in_width;
   pDead->surfaceHeight = pDead->d3d5DisplayH = in_height;
   pDead->surfaceStride = in_width * 2;
   memset(&pDead->renderState, 0, sizeof(pDead->renderState));
   pDead->_pHandleCache  = new HandleCache(4096, pDead);
   pDead->_pTextureCache = new TextureCache(4096, NULL);
   RectI clipRect;
   clipRect.upperL.x = 0; clipRect.upperL.y = 0;
   clipRect.lowerR.x = in_width;
   clipRect.lowerR.y = in_height;
   pDead->setClipRect(&clipRect);
   return pDead;
}

//------------------------------------------------------------------------------
// NAME 
//    void 
//    Surface::emitPoly()
//    
// DESCRIPTION 
//    Sends the submitted vertices to the PolyQueue, breaking it up into
//   texture/lightmap components if required...
//
// NOTES 
//------------------------------------------------------------------------------
void 
Surface::emitPoly(const bool  in_bitmapOverride,
                  const DWORD in_bitmapKey)
{
   AssertFatal(numVerticesEmitted >= 3, "Error, not enough vertices...");

   if (d3d5NoDraw() == true) {   // D3D5 release 2
      numVerticesEmitted = 0;
      return;
   }

   GFXMetrics.incEmittedPolys();
   d3d5MapVerts(pD3DTLVertexBuffer, numVerticesEmitted, in_bitmapOverride ? 0.5f : 0.0f);   // D3D5 release 3

   GFXFillMode useFillMode;
   if (in_bitmapOverride == true)
      useFillMode = GFX_FILL_TEXTURE;
   else
      useFillMode = fillMode;

   // Now add a delayed render request to the buffer, making sure that the
   //  added vertices in pD3DTLVertexBuffer are properly transformed before
   //  finalized in pD3DTLQueueBuffer...
   //
   if (useFillMode == GFX_FILL_TWOPASS) {
      emitTwoPassPoly();
   } else if (useFillMode == GFX_FILL_TEXTURE) {
      HandleCacheEntry* pEntry = _pHandleCache->getCurrEntry();
      DWORD key;
      bool  clamp;
      if (in_bitmapOverride == true) {
         key = in_bitmapKey;
         clamp = true;
      } else {
         if (pEntry == NULL) {   // D3D5 release 2: no texture was ever set
            numVerticesEmitted = 0;
            return;
         }
         key = DWORD(pEntry->bmp);
         clamp = pEntry->clamp;
      }

      emitTexturePoly(key, in_bitmapOverride, clamp);
   } else if (useFillMode == GFX_FILL_CONSTANT) {
      emitConstantPoly();
   } else {
      AssertFatal(0, "Unknown fill mode...");
   }

   // Poly has been queued, we can zero the emitted vertices...
   //
   numVerticesEmitted = 0;
   GFXMetrics.incRenderedPolys();
}


void 
Surface::emitTwoPassPoly()
{
   D3DTLVERTEX lmapVertBuff[MAX_NUM_VERTICES];
   HandleCacheEntry* pEntry = _pHandleCache->getCurrEntry();
   if (pEntry == NULL)   // D3D5 release 2
      return;

   // Copy and Scale vertices...
   //
   memcpy(lmapVertBuff, pD3DTLVertexBuffer, numVerticesEmitted * sizeof(D3DTLVERTEX));
   
   for (int i = 0; i < numVerticesEmitted; i++) {
      pD3DTLVertexBuffer[i].tu *= pEntry->texScale.x;
      pD3DTLVertexBuffer[i].tu += pEntry->texOffset.x;
      pD3DTLVertexBuffer[i].tv *= pEntry->texScale.y;
      pD3DTLVertexBuffer[i].tv += pEntry->texOffset.y;

      lmapVertBuff[i].tu *= pEntry->lMapScale.x;
      lmapVertBuff[i].tu += pEntry->lMapOffset.x;
      lmapVertBuff[i].tv *= pEntry->lMapScale.y;
      lmapVertBuff[i].tv += pEntry->lMapOffset.y;
   }

   // D3D5: the two passes are drawn.  Dynamix's emitTwoPassPoly stopped after the coordinates (the same in
   //  Tribes' obs/gD3DSfc.cpp), so GridRender's terrain (GFX_FILL_TWOPASS, grdRender.cpp setContext) was never drawn.
   //  The pass setup is Dynamix's own PolyQueue::prepareTwoPassPoly (gD3DPQueue.cpp); the light-map pass multiplies
   //  the texture already drawn (dest = dest * lightmap).
   //
   // Pass 1: the texture (a callback texture is regenerated by the cache)
   if (_pTextureCache->setCurrentTexture(pEntry->key) == false) {
      if (pEntry->cb == NULL)
         _pTextureCache->downloadBitmap(this, (GFXBitmap*)pEntry->key, pEntry->key);
      else
         _pTextureCache->downloadBitmap(this, pEntry->cb, pEntry->handle, pEntry->size, pEntry->key);
   }
   setShadeEnable(shadeSource != GFX_SHADE_NONE, true);
#if 0 //D3D5: the haze is its own third pass below, as OpenGL's
   if (hazeSource != GFX_HAZE_NONE) {
      setFogEnable(true, true);
      setRenderState(D3DRENDERSTATE_FOGCOLOR, D3DRGB(hazeColor.r, hazeColor.g, hazeColor.b));
   } else {
      setFogEnable(false, true);
   }
#else
   setFogEnable(false, true);
#endif
   setColorKey(false, true);
   setFilterEnable(true, true);
   setWrapEnable(!pEntry->clamp, true);
   setZEnable(true, true);
   setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ONE);
   setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      false);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, false);
   _pTextureCache->activateCurrentTexture(this);
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer, numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting two-pass texture: %s", D3DAppErrorToString(result)));

   if (pEntry->lMap == NULL) {
      emitTwoPassHaze();   // D3D5
      return;
   }

   // Pass 2: the light map, key = the light map pointer
   if (_pTextureCache->setCurrentTexture(DWORD(pEntry->lMap)) == false)
      _pTextureCache->downloadLightMap(this, pEntry->lMap, DWORD(pEntry->lMap));
   setShadeEnable(false, true);
#if 0 //D3D5: the haze is its own third pass below, as OpenGL's
   if (hazeSource != GFX_HAZE_NONE) {
      setFogEnable(true, true);
      setRenderState(D3DRENDERSTATE_FOGCOLOR, D3DRGB(1.0, 1.0, 1.0));
   } else {
      setFogEnable(false, true);
   }
#else
   setFogEnable(false, true);
#endif
   setColorKey(false, true);
   setWrapEnable(false, true);
   setZEnable(true, true);
   setFilterEnable(true, true);
   // D3D5: activateCurrentTexture writes the texture's own SRCBLEND/DESTBLEND/BLENDENABLE, so it comes
   //  first and the multiply blend after it (the other way round the light map replaces the texture)
   _pTextureCache->activateCurrentTexture(this);
   setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ZERO);
   setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_SRCCOLOR);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
   result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DVT_TLVERTEX,
                                                      (void*)lmapVertBuff, numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting two-pass light map: %s", D3DAppErrorToString(result)));
   d3d5CountDraw(result);   // D3D5
   s_d3d5Seen.terrain++;
   // D3D5: the haze colour back after the light-map pass's white.  The fog colour is
   //  otherwise set only by SetHazeColorCF/I (gD3DFn.cpp), so every hazed poly drawn after a terrain square
   //  (shapes, interiors, everything after the terrain) fogged towards white: a white-out that grows with distance.
   //  OpenGL's haze is its own pass in the haze colour (gOGLFn.cpp HazeTriCache::flushCache).
   if (hazeSource != GFX_HAZE_NONE)   // D3D5: with the gamma
      setRenderState(D3DRENDERSTATE_FOGCOLOR, D3DRGB(d3d5GammaF(hazeColor.r), d3d5GammaF(hazeColor.g),
                                                     d3d5GammaF(hazeColor.b)));
   emitTwoPassHaze();   // D3D5
   setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ONE);
   setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      false);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, false);
}

// D3D5: the haze of a two-pass (terrain) poly once over texture x light map, as OpenGL's
//  EmitPoly2Pass + HazeTriCache::flushCache (gOGLFn.cpp): an untextured pass in the haze colour, alpha = haze,
//  SRCALPHA/INVSRCALPHA.  With fog on both passes (the texture towards the haze colour, the light map towards
//  white) the product, (T(1-h) + Hh)(L(1-h) + h), would be darker than OpenGL's TL(1-h) + Hh wherever the light
//  map is dark and the haze partial: the mid distance.  The vertex hazer left 1 - haze in the specular alpha.
void
Surface::emitTwoPassHaze()
{
   if (hazeSource == GFX_HAZE_NONE || numVerticesEmitted < 3)
      return;
   D3DTLVERTEX hazeVertBuff[MAX_NUM_VERTICES];
   memcpy(hazeVertBuff, pD3DTLVertexBuffer, numVerticesEmitted * sizeof(D3DTLVERTEX));
   const bool inv = isAlphaInverted();
   for (int i = 0; i < numVerticesEmitted; i++) {
      float h = 1.0f - float(hazeVertBuff[i].specular >> 24) / 255.0f;
      if (inv == true)
         h = 1.0f - h;
      hazeVertBuff[i].color    = D3DRGBA(d3d5GammaF(hazeColor.r), d3d5GammaF(hazeColor.g),
                                         d3d5GammaF(hazeColor.b), h);   // D3D5: with the gamma
      hazeVertBuff[i].specular = D3DRGBA(0.0, 0.0, 0.0, 1.0);
   }
   setRenderState(D3DRENDERSTATE_TEXTUREHANDLE, NULL);
   setFogEnable(false, true);
   setColorKey(false, true);
   setZEnable(true, true);
   setRenderState(D3DRENDERSTATE_SRCBLEND,  inv ? D3DBLEND_INVSRCALPHA : D3DBLEND_SRCALPHA);
   setRenderState(D3DRENDERSTATE_DESTBLEND, inv ? D3DBLEND_SRCALPHA    : D3DBLEND_INVSRCALPHA);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DVT_TLVERTEX,
                                                      (void*)hazeVertBuff, numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting two-pass haze: %s", D3DAppErrorToString(result)));
   setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ONE);
   setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      false);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, false);
}


void 
Surface::emitTexturePoly(DWORD      in_key,
                         const bool in_bitmapOverride,
                         const bool in_clamp)
{
   HandleCacheEntry* pEntry = _pHandleCache->getCurrEntry();

   // D3D5 release 2: no bitmap, or one without texels: nothing is drawn
   {
      const GFXBitmap* pBM = (const GFXBitmap*)in_key;
      if (pBM == NULL || (pBM->pMipBits[0] == NULL && pBM->pBits == NULL))
         return;
   }

   // Scale vertices...
   //
   if (in_bitmapOverride == false) {
      for (int i = 0; i < numVerticesEmitted; i++) {
         pD3DTLVertexBuffer[i].tu *= pEntry->texScale.x;
         pD3DTLVertexBuffer[i].tu += pEntry->texOffset.x;
         pD3DTLVertexBuffer[i].tv *= pEntry->texScale.y;
         pD3DTLVertexBuffer[i].tv += pEntry->texOffset.y;
      }
   }

   // Make sure the texture is set and on the card
   //
#if 0 //D3D5: Dynamix chose the route by the surface state at the first download, and
      // the one key (the bitmap pointer) kept that route until the texture was unloaded: the lens flare
      // (simPlanet.cpp sets setTransparency(TRUE) for every non-OpenGL device) went the colour-key route
      // and lost its texel alpha; a BMA_TRANSPARENT bitmap first drawn with transparency off kept index 0
      // as its palette colour.
   if (_pTextureCache->setCurrentTexture(in_key) == false) {
      // We know that:
      //  textured polys are not callback
      //  texture key is the bitmap pointer...
      //
      if (transparencyEnabled == true) {
         _pTextureCache->downloadTransparentBitmap(this, (GFXBitmap*)in_key, in_key);
      } else if (alphaSource == GFX_ALPHA_TEXTURE) {
         _pTextureCache->downloadAlphaBitmap(this, (GFXBitmap*)in_key, in_key);
      } else {
         pTextureCache->downloadBitmap(this, (GFXBitmap*)in_key, in_key);
      }
   }
#else
   // D3D5: the route by the bitmap's attribute, as OpenGL's cacheBitmap (gOGLTx.cpp): BMA_TRANSLUCENT
   //  -> alpha munger (texel alpha from a translucent sub-palette), BMA_TRANSPARENT -> transparent munger
   //  (index 0 keyed), else normal; a plain bitmap drawn with GFX_ALPHA_TEXTURE takes the alpha munger (as
   //  OpenGL's packed texture keeps a translucent sub-palette's alpha) under its own key (pointer | 1; bitmap
   //  pointers are 4-aligned), so one key always holds one route.
   {
      const GFXBitmap* pBM = (const GFXBitmap*)in_key;
      int route = 0;   // 0 normal, 1 alpha, 2 transparent
      if (pBM != NULL) {
         if ((pBM->attribute & BMA_TRANSLUCENT) != 0)      route = 1;
         else if ((pBM->attribute & BMA_TRANSPARENT) != 0) route = 2;
         else if (alphaSource == GFX_ALPHA_TEXTURE)        route = 1;
      }
      DWORD key = in_key;
      if (route == 1 && pBM != NULL && (pBM->attribute & BMA_TRANSLUCENT) == 0)
         key = in_key | 1;
      if (_pTextureCache->setCurrentTexture(key) == false) {
         if (route == 2)
            _pTextureCache->downloadTransparentBitmap(this, pBM, key);
         else if (route == 1)
            _pTextureCache->downloadAlphaBitmap(this, pBM, key);
         else
            pTextureCache->downloadBitmap(this, pBM, key);
         if (_pTextureCache->hasCurrentTexture() == false)
            return;   // D3D5 release 2: the device gave no texture for it
      }
   }
#endif

   if (shadeSource != GFX_SHADE_NONE)
      setShadeEnable(true, true);
   else
      setShadeEnable(false, true);

   if (hazeSource != GFX_HAZE_NONE)
      setFogEnable(true, true);
   else
      setFogEnable(false, true);

   if (in_clamp == true)
      setWrapEnable(false, true);
   else
      setWrapEnable(true, true);

   setZEnable(isZEnabled, true);

   // If this is a bitmap, draw wo/ filtering
   //
   setFilterEnable(!in_bitmapOverride, true);
   // D3D5: a BMA_TRANSPARENT texture is magnified NEAREST, as OpenGL's cacheBitmap
   //  (gOGLTx.cpp magFilter), so key-coloured texels are not blended into its edges. 2D bitmaps stay NEAREST
   //  (Dynamix): OpenGL filters them LINEAR, but the pow2 padding beside a bitmap would then
   //  bleed into its right and bottom edges.
   if (in_bitmapOverride == false && in_key != 0 &&
       (((const GFXBitmap*)in_key)->attribute & BMA_TRANSPARENT) != 0)
      setRenderState(D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_NEAREST);
   // D3D5: a texture with mip levels is minified as OpenGL's GL_LINEAR_MIPMAP_NEAREST (one level,
   //  bilinear) = D3DFILTER_MIPLINEAR in DirectX 5's naming.  Never with $pref::D3D::MipMaps off (one level each).
   if (in_bitmapOverride == false && _pTextureCache->currentHasMips() == true)
      setRenderState(D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_MIPLINEAR);

   // finalize render settings
   _pTextureCache->activateCurrentTexture(this);
   if (in_bitmapOverride == false) {
      applyAlphaSourceBlend(true);   // D3D5
   } else {
      // D3D5: a 2D bitmap blends as the OpenGL device's bitmapDraw (gOGLFn.cpp): never by the scene's
      //  alpha source (that made see-through menus); SRCALPHA/INVSRCALPHA with vertex alpha = constant
      //  alpha only when the bitmap is translucent or the constant alpha is not 1; otherwise the munger's blend.
      const GFXBitmap* pBM = (const GFXBitmap*)in_key;
      if ((pBM->attribute & BMA_TRANSLUCENT) != 0 || constantAlpha != 1.0f) {
         UInt32 a = UInt32(constantAlpha * 255.0f);
         if (isAlphaInverted() == true)
            a = 255 - a;
         for (int i = 0; i < numVerticesEmitted; i++)
            pD3DTLVertexBuffer[i].color = (pD3DTLVertexBuffer[i].color & 0x00ffffff) | (a << 24);
         const bool inv = isAlphaInverted();
         setRenderState(D3DRENDERSTATE_SRCBLEND,  inv ? D3DBLEND_INVSRCALPHA : D3DBLEND_SRCALPHA);
         setRenderState(D3DRENDERSTATE_DESTBLEND, inv ? D3DBLEND_SRCALPHA    : D3DBLEND_INVSRCALPHA);
         setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
         setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
         setRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA);
      }
   }

   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN,
                                                      D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer,
                                                      numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   d3d5CountDraw(result);   // D3D5
   if (in_bitmapOverride == false) {
      if (alphaSource == GFX_ALPHA_TEXTURE && transparencyEnabled == true) {
         if (constantAlpha > s_d3d5Seen.flareAlpha)
            s_d3d5Seen.flareAlpha = constantAlpha;
         s_d3d5Seen.flares++;
      } else if (alphaSource == GFX_ALPHA_ADD && isZEnabled == GFX_ZTEST) {
         const float w = pD3DTLVertexBuffer[0].rhw;
         if (s_d3d5Seen.effects == 0 || w > s_d3d5Seen.effectNear)
            s_d3d5Seen.effectNear = w;
         if (s_d3d5Seen.effects == 0 || w < s_d3d5Seen.effectFar)
            s_d3d5Seen.effectFar = w;
         s_d3d5Seen.effects++;
      } else if (alphaSource != GFX_ALPHA_NONE && isZEnabled == GFX_ZTEST) {
         s_d3d5Seen.others++;   // translucent effects and shadows
      }
   }
   AssertWarn(result == D3D_OK, avar("Problem emitting polygon: %s",
                                     D3DAppErrorToString(result)));
}


void 
Surface::emitConstantPoly()
{
   if (shadeSource != GFX_SHADE_NONE)
      setShadeEnable(true, true);
   else
      setShadeEnable(false, true);

   if (hazeSource != GFX_HAZE_NONE)
      setFogEnable(true, true);
   else
      setFogEnable(false, true);
   
   // D3D5: every alpha source as the OpenGL device (was CONSTANT/FILL only; VERTEX/ADD/SUB drew opaque)
   applyAlphaSourceBlend(false);

   setZEnable(isZEnabled, true);
   setRenderState(D3DRENDERSTATE_TEXTUREHANDLE, NULL);
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN,
                                                      D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer,
                                                      numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting polygon: %s",
                                     D3DAppErrorToString(result)));
}

//------------------------------------------------------------------------------
// D3D5 (written for this release, not Dynamix's): the blend for the current alpha source, as the
//  shipped OpenGL device's SetAlphaSource (gOGLFn.cpp) sets it.  This device took the blend only from the
//  texture munger, so CONSTANT/VERTEX/ADD/SUB textured polys drew opaque (ADD: a glow on a black square).
//  Called after activateCurrentTexture, which writes the munger's own blend.  NONE and TEXTURE keep the
//  munger's blend on textured polys (transparent and alpha bitmaps carry their own); untextured they are opaque.
//  A driver with "backwards alpha" (driverAlphaInverted) stores 255 - alpha, so SRCALPHA and INVSRCALPHA swap.
//  The vertex alpha comes from vertexAlpher (setAlphaConstant for ADD/SUB, as OpenGL uses m_constantAlpha).
//------------------------------------------------------------------------------
void
Surface::applyAlphaSourceBlend(const bool in_textured)
{
   const bool inv = isAlphaInverted();
   const D3DBLEND srcA    = inv ? D3DBLEND_INVSRCALPHA : D3DBLEND_SRCALPHA;
   const D3DBLEND invSrcA = inv ? D3DBLEND_SRCALPHA    : D3DBLEND_INVSRCALPHA;

   switch (alphaSource) {
     case GFX_ALPHA_TEXTURE:
      // D3D5: as OpenGL (SRC_ALPHA/ONE_MINUS_SRC_ALPHA, MODULATE): texture alpha times the constant
      //  alpha (lens flare, simPlanet.cpp); with the munger's blend the flare drew opaque
      if (in_textured == false)
         goto opaque;
     case GFX_ALPHA_CONSTANT:
     case GFX_ALPHA_VERTEX:
     case GFX_ALPHA_FILL:
      setRenderState(D3DRENDERSTATE_SRCBLEND,  srcA);
      setRenderState(D3DRENDERSTATE_DESTBLEND, invSrcA);
      break;
     case GFX_ALPHA_ADD:
      setRenderState(D3DRENDERSTATE_SRCBLEND,  srcA);
      setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
      break;
     case GFX_ALPHA_SUB:
      setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ZERO);
      setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCCOLOR);
      break;
     default:   // GFX_ALPHA_NONE
     opaque:
      if (in_textured == false) {
         setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ONE);
         setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
         setRenderState(D3DRENDERSTATE_BLENDENABLE,      false);
         setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, false);
      }
      return;
   }
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
   // The vertex colour and alpha must reach the pixel: DECAL (setShadeEnable(false)) ignores both.
   //  setShadeNone writes white RGB, so MODULATEALPHA changes only the alpha then.
   if (in_textured == true)
      setRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA);
}

//------------------------------------------------------------------------------
// D3D5: lines and points drawn opaque, untextured and unfogged, as the OpenGL device's DrawLine2d /
//  DrawPoint (setBlendMode(GL_ONE, GL_ZERO)); this device left whatever the last poly had set.
//------------------------------------------------------------------------------
void
Surface::set2dPrimitiveState()
{
   setRenderState(D3DRENDERSTATE_TEXTUREHANDLE, NULL);
   setRenderState(D3DRENDERSTATE_SRCBLEND,  D3DBLEND_ONE);
   setRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
   setRenderState(D3DRENDERSTATE_BLENDENABLE,      false);
   setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, false);
   setRenderState(D3DRENDERSTATE_COLORKEYENABLE,   false);
   setFogEnable(false, true);
}

// D3D5 release 3 (menus): a line as the squares its 640x480 pixels are on the screen, both end pixels included: one
//  rectangle for each run of pixels in a row (a straight line is one). A line primitive would be one screen pixel thin.
void
Surface::d3d5ScaledLine()
{
   enum { RUNS = 16 };
   const D3DTLVERTEX model = pD3DTLVertexBuffer[0];
   Int32 x0 = Int32(pD3DTLVertexBuffer[0].sx), y0 = Int32(pD3DTLVertexBuffer[0].sy);
   Int32 x1 = Int32(pD3DTLVertexBuffer[1].sx), y1 = Int32(pD3DTLVertexBuffer[1].sy);
   const bool steep = abs(y1 - y0) > abs(x1 - x0);
   Int32 t;
   if (steep == true)              { t = x0; x0 = y0; y0 = t;   t = x1; x1 = y1; y1 = t; }   // x = the longer axis
   if (x1 < x0)                    { t = x0; x0 = x1; x1 = t;   t = y0; y0 = y1; y1 = t; }
   const Int32 n = x1 - x0, d = y1 - y0;

   Int32 num = 0, runStart = x0, runY = y0;
   for (Int32 x = x0; x <= x1 + 1; x++) {
      Int32 y = runY;
      if (x <= x1 && n > 0) {      // the nearest row; halfway between two, the smaller
         const Int32 a = 2 * (x - x0) * d - n, b = 2 * n;
         y = y0 + ((a >= 0) ? (a + b - 1) / b : -((-a) / b));
      }
      if (x <= x1 && y == runY)
         continue;
      float l = float(runStart), r = float(x), u = float(runY), w = float(runY + 1);
      if (steep == true) { const float s = l, e = r; l = u; r = w; u = s; w = e; }
      const float cx[6] = { l, r, r, l, r, l };   // clockwise, as DrawRect_f's
      const float cy[6] = { u, u, w, u, w, w };
      D3DTLVERTEX* pV = &pD3DTLVertexBuffer[num * 6];
      for (Int32 i = 0; i < 6; i++) {
         pV[i]    = model;
         pV[i].sx = D3DVALUE(cx[i]);
         pV[i].sy = D3DVALUE(cy[i]);
      }
      num++;
      runStart = x;
      runY     = y;
      if (num == RUNS || x > x1) {
         d3d5MapVerts(pD3DTLVertexBuffer, num * 6, 0.0f);
         pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLELIST, D3DVT_TLVERTEX,
                                                         (void*)pD3DTLVertexBuffer, num * 6, D3DDP_DONOTCLIP);
         num = 0;
      }
   }
}

void
Surface::emitLine()
{
   if (d3d5NoDraw() == true) { numVerticesEmitted = 0; return; }   // D3D5 release 2
   set2dPrimitiveState();
   if (d3d5Scaled == true) {   // D3D5 release 3 (menus)
      d3d5ScaledLine();
      numVerticesEmitted = 0;
      GFXMetrics.incRenderedPolys();
      return;
   }
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_LINELIST,
                                                      D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer, 2,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting line: %s",
                                     D3DAppErrorToString(result)));
   // D3D5: the end pixel too, as OpenGL's DrawLine2d draws both end points as GL_POINTS
   //  (gOGLFn.cpp); D3D's line rule leaves the last pixel out (rectangle corners with a gap)
   pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_POINTLIST, D3DVT_TLVERTEX,
                                                   (void*)&pD3DTLVertexBuffer[1], 1, D3DDP_DONOTCLIP);

   // Point has been queued, we can zero the emitted vertices...
   //
   numVerticesEmitted = 0;
   GFXMetrics.incRenderedPolys();
}

//------------------------------------------------------------------------------
// D3D5: a filled 2D rect (DrawRect_f) as the OpenGL device's: untextured, unfogged, not
//  by the scene's alpha source; ONE/ZERO, or SRCALPHA/INVSRCALPHA (vertex alpha = constant alpha) when the
//  constant alpha is not 1. Dynamix sent it through emitPoly/emitConstantPoly, which took the alpha-source
//  blend the 3D scene left (ADD = additive rects).
//------------------------------------------------------------------------------
void
Surface::emitRect2d(const bool in_centred)
{
   if (d3d5NoDraw() == true) { numVerticesEmitted = 0; return; }   // D3D5 release 2
   set2dPrimitiveState();
   d3d5MapVerts(pD3DTLVertexBuffer, numVerticesEmitted, in_centred ? 0.5f : 0.0f);   // D3D5 release 3
   if (constantAlpha != 1.0f) {
      const bool inv = isAlphaInverted();
      setRenderState(D3DRENDERSTATE_SRCBLEND,  inv ? D3DBLEND_INVSRCALPHA : D3DBLEND_SRCALPHA);
      setRenderState(D3DRENDERSTATE_DESTBLEND, inv ? D3DBLEND_SRCALPHA    : D3DBLEND_INVSRCALPHA);
      setRenderState(D3DRENDERSTATE_BLENDENABLE,      true);
      setRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, true);
   }
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_TRIANGLEFAN,
                                                      D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer, numVerticesEmitted,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting rect: %s",
                                     D3DAppErrorToString(result)));
   numVerticesEmitted = 0;
   GFXMetrics.incRenderedPolys();
}

void 
Surface::emitPoint()
{
   if (d3d5NoDraw() == true) { numVerticesEmitted = 0; return; }   // D3D5 release 2
   set2dPrimitiveState();
   if (d3d5Scaled == true) {   // D3D5 release 3 (menus): the square its 640x480 pixel is on the screen
      pD3DTLVertexBuffer[1] = pD3DTLVertexBuffer[0];
      d3d5ScaledLine();
      numVerticesEmitted = 0;
      GFXMetrics.incRenderedPolys();
      return;
   }
   HRESULT result =
      pD3DDevice2Vector[deviceMinorId]->DrawPrimitive(D3DPT_POINTLIST,
                                                      D3DVT_TLVERTEX,
                                                      (void*)pD3DTLVertexBuffer, 1,
                                                      D3DDP_DONOTCLIP);
   AssertWarn(result == D3D_OK, avar("Problem emitting line: %s",
                                     D3DAppErrorToString(result)));

   // Point has been queued, we can zero the emitted vertices...
   //
   numVerticesEmitted = 0;
   GFXMetrics.incRenderedPolys();
}


//------------------------------------------------------------------------------
// NAME 
//    void 
//    Surface::clearScreen(GFXSurface *io_pSurface, DWORD in_color)
//    
// DESCRIPTION 
//    Simple (hah!) clearscreen function.  Must regenerate the D3DMaterial
//   used to clear the screen if the previous clear was a different color...
//    
// NOTES 
//    Does NOT clear the ZBuffer currently...
//------------------------------------------------------------------------------
void 
Surface::clearScreen(DWORD in_color)
{
   if (d3d5NoDraw() == true || pPalette == NULL)   // D3D5 release 2
      return;
   AssertFatal(pPalette != NULL, "Error, no palette on surface!");
   AssertFatal(in_color >= 0 && in_color <= 255,
               "Error, invalid color in ClearScreen");
   AssertFatal(pD3D2Vector[deviceMinorId] != NULL, "Error, no IDirect3D2");
   AssertFatal(pD3DDevice2Vector[deviceMinorId] != NULL,
               "Error, no IDirect3DDevice2");
   AssertFatal(pViewport != NULL, "Error, no viewport to clear...");


   //D3D5: the master colours are sub-palette 0 (GFXPalette::palette[0]), as the OpenGL device reads them
   if (!((memcmp(&pPalette->palette[0].color[in_color], &currBGColor, sizeof(PALETTEENTRY)) == 0) &&
         pBGMaterial != NULL)) {
      // Need to regen the background material...
      //
      IDirect3DMaterial2 *pTempMaterial = NULL;
      D3DMATERIAL         tempMat;

      PALETTEENTRY* pBGColor = &pPalette->palette[0].color[in_color];
      D3DCOLORVALUE d3dCVal;

      if (pBGMaterial != NULL) {
         // Get rid of any old bg material...
         //
         pBGMaterial->Release();
         pBGMaterial = NULL;
         hBGMaterial = NULL;
      }
      
      memcpy(&currBGColor, &pPalette->palette[0].color[in_color],
             sizeof(PALETTEENTRY));

      d3dCVal.r = D3DVALUE(pBGColor->peRed)   / D3DVALUE(255);
      d3dCVal.g = D3DVALUE(pBGColor->peGreen) / D3DVALUE(255);
      d3dCVal.b = D3DVALUE(pBGColor->peBlue)  / D3DVALUE(255);
      d3dCVal.a = D3DVALUE(0.0);
      
      memset(&tempMat, 0, sizeof(D3DMATERIAL));

      tempMat.dwSize  = sizeof(D3DMATERIAL);
      tempMat.diffuse = d3dCVal;
      
      // Create the material...
      //
      HRESULT result = pD3D2Vector[deviceMinorId]->CreateMaterial(&pTempMaterial,
                                                                  NULL);
      AssertWarn(result == D3D_OK, "Error, could not create new bg material");
      if (result != D3D_OK)
         return;

      pBGMaterial = pTempMaterial;
      pBGMaterial->SetMaterial(&tempMat);
      
      result = pBGMaterial->GetHandle(pD3DDevice2Vector[deviceMinorId],
                                      &hBGMaterial);
      AssertWarn(result == D3D_OK, "Could not get handle for bg material");
      if (result != D3D_OK) {
         pBGMaterial->Release();
         pBGMaterial = NULL;
         return;
      }

      result = pViewport->SetBackground(hBGMaterial);
      AssertWarn(result == D3D_OK, "Could not set bg handle for viewport");
      if (result != D3D_OK) {
         pBGMaterial->Release();
         pBGMaterial = NULL;
         hBGMaterial = NULL;
         return;
      }
   }

   // Create a dummy clear rect, and clear the screen...
   //
   D3DRECT dummyRect;
   dummyRect.x1 = 0;
   dummyRect.y1 = 0;
   dummyRect.x2 = surfaceWidth;
   dummyRect.y2 = surfaceHeight;
   if (d3d5Scaled == true)   // D3D5 release 3 (menus)
      memcpy(&dummyRect, &d3d5Area, sizeof(dummyRect));   // both are left, top, right, bottom
   
   pViewport->Clear(1, &dummyRect, D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER);
}


//------------------------------------------------------------------------------
// NAME 
//    void 
//    Surface::clearZBuffer()
//    
// ARGUMENTS 
//    
// NOTES 
//    
//------------------------------------------------------------------------------
void 
Surface::clearZBuffer()
{
   if (d3d5NoDraw() == true)   // D3D5 release 2
      return;
   AssertFatal(pViewport != NULL, "Error, cannot clear without a viewport...");

   D3DRECT dummyRect;

   dummyRect.x1 = 0;
   dummyRect.y1 = 0;
   dummyRect.x2 = surfaceWidth - 1;
   dummyRect.y2 = surfaceHeight - 1;
   if (d3d5Scaled == true)   // D3D5 release 3 (menus)
      memcpy(&dummyRect, &d3d5Area, sizeof(dummyRect));
   
   HRESULT result = pViewport->Clear(1, &dummyRect, D3DCLEAR_ZBUFFER);
   AssertWarn(result == D3D_OK, avar("Error clearing ZBuffer: %s",
                                     D3DAppErrorToString(result)));
}


//------------------------------------------------------------------------------
// NAME 
//    Int32 Surface::getNumDevices()
//    
// ARGUMENTS 
//    
// NOTES 
//    
//------------------------------------------------------------------------------
Int32 
Surface::getNumDevices()
{
   AssertFatal(initialized == true, "Error getNumDevices called before Direct3D::Surface::init()");
   
   // Number of devices is the number of non-NULL pointers in
   //  the pD3D2Vector...
   //
   int numDevices = 0;
   for (int i = 0; i < pD3D2Vector.size(); i++) {
      if ((pD3D2Vector[i] != NULL) && (D3DDevDescVector[i].valid == true))
         numDevices++;
   }
   
   return numDevices;
}


//------------------------------------------------------------------------------
// NAME 
//    bool 
//    Surface::setDisplayMode(Int32 in_width, Int32 in_height, Int32 in_bitDepth)
//    
// ARGUMENTS 
//    
// NOTES 
//    
//------------------------------------------------------------------------------
bool 
Surface::setDisplayMode(Int32 in_width, Int32 in_height,
                        Int32 in_bitDepth, Int32 in_deviceMinorId)
{
   HRESULT result;

   AssertFatal(D3DSurfaceHWnd,
               "Error, called D3D::Surface::setDisplayMode w/ bad HWND");

   if (cooperativeLevelSet == false) {
      
      result = pDD2Vector[in_deviceMinorId]->SetCooperativeLevel(D3DSurfaceHWnd,
                                                                 DDSCL_NOWINDOWCHANGES | 
                                                                 DDSCL_EXCLUSIVE | 
                                                                 DDSCL_FULLSCREEN | 
                                                                 DDSCL_ALLOWMODEX | 
                                                                 DDSCL_ALLOWREBOOT); 
      AssertWarn(result == DD_OK, "Error setting CoopLevel in Direct3D::Surface::setDisplayMode");
      if (result != DD_OK)
         return false;
      
      cooperativeLevelSet = true;
   };
   
	result = pDD2Vector[in_deviceMinorId]->SetDisplayMode(in_width, in_height,
                                                         in_bitDepth, 0, 0);
	AssertWarn(result == DD_OK,
              "Direct3D::Surface::setDisplayMode: Error setting display mode");
	if ( result != DD_OK ) {
      // D3D5 release 2: exclusive full screen without a mode is given up again, or the desktop stays blocked
      pDD2Vector[in_deviceMinorId]->SetCooperativeLevel(D3DSurfaceHWnd, DDSCL_NORMAL);
      return false;
   }

   modeWidth  = in_width;
   modeHeight = in_height;
   modeDepth  = in_bitDepth;
   
   return true;
}


void 
Surface::processMessage(const int   /*in_argc*/,
                        const char* in_argv[])
{
   if (strcmp(in_argv[0], "lightMaps") == 0) {
      lightMapsEnabled = !lightMapsEnabled;
   } else if (strcmp(in_argv[0], "flushCache") == 0) {
      flushTextureCache();
   }
   
}


//------------------------------------------------------------------------------
// NAME 
//    enumDDCallBack(LPGUID lpGUID, LPSTR lpDriverDescription, LPSTR lpDriverName)
//    
// DESCRIPTION 
//    Class function to handle enumeration of DirectDraw Devices.
//    
// ARGUMENTS 
//    lpGUID              - GUID of DirectDraw Device
//    lpDriverDescription - obv.
//    lpDriverName        - obv.
//    
// RETURNS 
//    DDENUMRET_OK     - Continue enumerating DD devices
//    DDENUMRET_CANCEL - Stop enumerating devices
//    
// NOTES 
//------------------------------------------------------------------------------
BOOL 
Surface::enumDDCallback(LPGUID lpGUID,
                        LPSTR /*lpDriverDescription*/,
                        LPSTR lpDriverName)
{
   HRESULT result;
   DDCAPS  ddHWCaps;
   DDCAPS  ddHELCaps;
   
   AssertFatal(g_lpDirectDrawCreate != NULL, "Error, bad function pointer in enumDDCallback");

   IDirectDraw*   pDD  = NULL;
   IDirectDraw2*  pDD2 = NULL;
   
   // Get the IDirectDraw interface for the GUID
   //
   result = g_lpDirectDrawCreate(lpGUID, &pDD, NULL);
   if (result != DD_OK) {
      AssertWarn(0, "DirectDrawCreate Failed");
      return DDENUMRET_OK;
   }

   // From this, get the IDD2 interface
   result = pDD->QueryInterface(IID_IDirectDraw2, (LPVOID *)&pDD2);
   if (result != DD_OK) {
      AssertWarn(0, "Failed to obtain IDirectDraw2 interface");
      pDD->Release();

      return DDENUMRET_OK;
   }
   
   // Ok, got both of what we need, check to see if these support a Direct3D
   // device...
   //
   ddHWCaps.dwSize  = sizeof(DDCAPS);
   ddHELCaps.dwSize = sizeof(DDCAPS);
   pDD2->GetCaps(&ddHWCaps, &ddHELCaps);
   
   if (!(ddHWCaps.dwCaps & DDCAPS_3D)) {
      // DirectDraw device is not 3d accelerated
      //
      pDD2->Release();
      pDD->Release();
      return DDENUMRET_OK;
   }

   // Ok, driver has a 3d accelerator, place it in the list (We no longer need
   //  the IDirectDraw* interface...)
   //
   char *ddName = new char[strlen("D3D-") + strlen(lpDriverName) + 2];
   strcpy(ddName, "D3D-");
   strcat(ddName, lpDriverName);

   pDD->Release();
   pDD2Vector.push_back(pDD2);
   pDDNameVector.push_back(ddName);

   // And Continue Enumerating...
   //
   return DDENUMRET_OK;
}



//------------------------------------------------------------------------------
// NAME 
//    enumD3DCallBack()
//    
// DESCRIPTION 
//    Class function to handle enumeration of Direct3D Devices.
//    
// ARGUMENTS 
//    lpGUID              - GUID of DirectDraw Device
//    lpDriverDescription - obv.
//    lpDriverName        - obv.
//    lpD3DHWDeviceDesc   - description of hardware caps of device
//    lpD3DHELDeviceDesc  - description of software ""
//    lpUserArg           - Address of a D3DDeviceDescriptor structure
//                           in which to place information about the device
//    
// RETURNS 
//    DDENUMRET_OK     - Continue enumerating D3D devices
//    DDENUMRET_CANCEL - Stop enumerating devices
//    
// NOTES
//    Checking the HWDevDesc for COLOR_RGB seems to be a poor way of checking
//   if the described device is hardware, but MS's example code seems to prefer
//   it.  Maybe a better way is possible?
//
//    --=-- GFX 3D Card Minimum Requirements encoded below --=--
//     - ZBuffer Bit depth of at least 16 bits
//     - ZBuffer Less/Equal Comparison (Two pass texturing requires LE cmp)
//     - Vertex Fogging
//     - Gouraud Fogging
//     - Alpha blending (INVSRCALPHA?)
//     - Gouraud Shading and interpolation of RGB lighting
//     - Perspective, alpha, and transparent texturing
//     - Two pass texturing ability
//------------------------------------------------------------------------------
inline void 
debugBadCard(const char *in_pError)
{
#ifdef DEBUG_BAD_CARD
   AssertWarn(0, in_pError);
#endif
}

HRESULT 
Surface::enumD3DCallback(LPGUID          lpGUID,
                         LPSTR           lpDeviceDescription,
                         LPSTR           lpDeviceName,
                         LPD3DDEVICEDESC lpD3DHWDeviceDesc,
                         LPD3DDEVICEDESC /*lpD3DHELDeviceDesc*/,
                         LPVOID          lpUserArg)
{
   D3DDeviceDescriptor* pDevDesc = (D3DDeviceDescriptor*)lpUserArg;

#if 0 //D3D5: through dxwrapper (Dd7to9) the software devices ("RGB Emulation", enumerated before the HAL)
      // report a full hardware description too (seen in a debugger: same caps, dcmColorModel RGB), so the first one taken
      // would be the software rasterizer. The software devices are known by their GUIDs (d3d.h) and skipped.
   if (lpD3DHWDeviceDesc->dcmColorModel == D3DCOLOR_RGB) {
#else
   if ((lpD3DHWDeviceDesc->dcmColorModel == D3DCOLOR_RGB) &&
       (lpGUID != NULL) &&
       (memcmp(lpGUID, &IID_IDirect3DRGBDevice,  sizeof(GUID)) != 0) &&
       (memcmp(lpGUID, &IID_IDirect3DRampDevice, sizeof(GUID)) != 0) &&
       (memcmp(lpGUID, &IID_IDirect3DMMXDevice,  sizeof(GUID)) != 0)) {
#endif
      // Device is hardware, check for minimum standards.
      //
      debugBadCard("Found hardware card, beginning capability scan...");
      debugBadCard(lpDeviceDescription);
      debugBadCard(lpDeviceName);
      bool success = true;
      if ((lpD3DHWDeviceDesc->dwFlags & D3DDD_DEVICEZBUFFERBITDEPTH) == 0) {
         // device has no zBuffer...
         AssertWarn(0, "No ZBuffer  (Fatal)");
         success = false;
      }
      
#if 0 //D3D5: dwDeviceZBufferBitDepth is a mask of DDBD_ bits; a driver with more than one depth
      // (AMD on Windows 11 through dxwrapper: 0x500 = DDBD_16|DDBD_32) failed all three equality tests, so no device was valid.
      // Dynamix's own z-buffer creation above (ddEncDepth & DDBD_32, then 24, then 16) reads it as a mask.
      if ((lpD3DHWDeviceDesc->dwDeviceZBufferBitDepth != DDBD_16) &&
          (lpD3DHWDeviceDesc->dwDeviceZBufferBitDepth != DDBD_24) &&
          (lpD3DHWDeviceDesc->dwDeviceZBufferBitDepth != DDBD_32)) {
#else
      if ((lpD3DHWDeviceDesc->dwDeviceZBufferBitDepth & (DDBD_16 | DDBD_24 | DDBD_32)) == 0) {
#endif
         // device's zbuffer does not meet minimum requirements
         debugBadCard("Insufficient ZBuffer bit depth  (Fatal)");
         success = false;
      }

      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwZCmpCaps & D3DPCMPCAPS_LESSEQUAL) == 0) {
         // device cannot perform proper zbuf'ing
         debugBadCard("Does not have Less/Equal Z Comparison  (Fatal)");
         success = false;
      }

      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwRasterCaps & D3DPRASTERCAPS_FOGVERTEX) == 0) {
         // device does not support vertex fogging
         debugBadCard("No vertex fogging  (Fatal)");
         success = false;
      }
      
      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwShadeCaps & D3DPSHADECAPS_FOGGOURAUD) == 0) {
         // no fogging caps
         debugBadCard("Does not gouraud interpolate fog  (Fatal)");
         success = false;
      }
      
      if (((lpD3DHWDeviceDesc->dpcTriCaps.dwSrcBlendCaps  & D3DPBLENDCAPS_SRCALPHA)    == 0) ||
          ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA) == 0)) {
         if (((lpD3DHWDeviceDesc->dpcTriCaps.dwSrcBlendCaps  & D3DPBLENDCAPS_INVSRCALPHA) == 0) ||
             ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCALPHA)    == 0)) {
            debugBadCard("Card has backwards alpha, still usable  (Warning)");
            pDevDesc->driverAlphaInverted = true;
         } else {
            // device is alpha unaware
            debugBadCard("Lacks proper alpha support (Source: SRCALPHA && Dest: INVSRCALPHA)  (Fatal)");
            success = false;
         }
      } else {
         pDevDesc->driverAlphaInverted = false;
      }
      
      if (pDevDesc->driverAlphaInverted == false) {
         if ((lpD3DHWDeviceDesc->dpcTriCaps.dwAlphaCmpCaps & D3DPCMPCAPS_LESSEQUAL) == 0) {
            debugBadCard("Card cannot do alpha cmp, transparencies will probably smudge  (Warning)");
            pDevDesc->driverAlphaCmp = false;
         } else {
            pDevDesc->driverAlphaCmp = true;
         }
      } else {
         if ((lpD3DHWDeviceDesc->dpcTriCaps.dwAlphaCmpCaps & D3DPCMPCAPS_GREATEREQUAL) == 0) {
            debugBadCard("Card cannot do alpha cmp, transparencies will probably smudge  (Warning)");
            pDevDesc->driverAlphaCmp = false;
         } else {
            pDevDesc->driverAlphaCmp = true;
         }
      }

      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwShadeCaps & D3DPSHADECAPS_COLORGOURAUDRGB) == 0) {
         // device cannot do gouraud shading...
         debugBadCard("Cannot gouraud interpolate vertex lighting  (Fatal)");
         success = false;
      }
      
      UInt32 mipModes = D3DPTFILTERCAPS_MIPLINEAR        | 
                        D3DPTFILTERCAPS_LINEARMIPNEAREST |
                        D3DPTFILTERCAPS_LINEARMIPLINEAR  |
                        D3DPTFILTERCAPS_MIPNEAREST;
      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureFilterCaps & mipModes) != 0) {
         pDevDesc->canDoMipmaps = true;

         // We need to set the filter mode we use in the driver, in order of
         //  preference.  Currently we choose the best mode available, probably
         //  there needs to be some clean way to make this user-selectable...
         // DMMNOTE DMMALARM!
         //
//         DWORD filterCaps = lpD3DHWDeviceDesc->dpcTriCaps.dwTextureFilterCaps;
//         if ((filterCaps & D3DPTFILTERCAPS_LINEARMIPLINEAR) != 0) {
//            // Tri-linear filtering...
//            //
//            pDevDesc->filterMode = D3DFILTER_LINEARMIPLINEAR;
//         } else if ((filterCaps & D3DPTFILTERCAPS_LINEARMIPNEAREST) != 0) {
//            // Bilinear filtering on the best available mipmap
//            //
//            pDevDesc->filterMode = D3DFILTER_LINEARMIPNEAREST;
//         }
//         else if ((filterCaps & D3DPTFILTERCAPS_MIPLINEAR) != 0) {
//            // Weighted average of the closest two mipmaps
//            //
//            pDevDesc->filterMode = D3DFILTER_MIPLINEAR;
//         }
//         else {
//            // Nearest texel in best mipmap
//            //
//            pDevDesc->filterMode = D3DFILTER_MIPNEAREST;
//         }
         pDevDesc->filterMode   = D3DFILTER_LINEAR;
      } else {
         debugBadCard("Cannot mipmap: still usable  (Warning)");
         pDevDesc->canDoMipmaps = false;

         // If the card can't mip, at least it should be bilinear capable, which
         //  we require for two-pass texturing
         pDevDesc->filterMode   = D3DFILTER_LINEAR;
      }

      DWORD reqTexCaps = D3DPTEXTURECAPS_ALPHA       |
                         D3DPTEXTURECAPS_PERSPECTIVE;
      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureCaps & reqTexCaps) != reqTexCaps) {
         // device does not support minimum texturing requrements
         debugBadCard("Missing Alpha or perspective correction  (Fatal)");
         success = false;
      }

      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureCaps & D3DPTEXTURECAPS_TRANSPARENCY) == 0) {
         debugBadCard("Does not support color keying: attempting to emulate w/ alpha surface  (Warning)");
         pDevDesc->canDoColorKey = false;
      } else {
         pDevDesc->canDoColorKey = true;
      }
      
      if ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureBlendCaps & D3DPTBLENDCAPS_MODULATE) == 0) {
         debugBadCard("Inadequate shading support: D3DPTFILTERCAPS_MODULATE  (Fatal)");
         success = false;
      }

      // Currently requiring two-pass texturing ability from cards. set bool
      //  in DevDescriptor structure to indicate if device is capable. May be
      //  desirable to add support for cards that cannot do this later?
      // Note: these logical ops are a nightmare to read, clean this up if
      //  possible DMMNOTE
      //
      if ((((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCCOLOR)    != 0) ||
           ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_INVSRCCOLOR) != 0)) &&
          ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureFilterCaps & D3DPTFILTERCAPS_LINEAR) != 0)) {

         pDevDesc->canDoTwoPass = true;
         if ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCCOLOR) != 0) {
            pDevDesc->colorLightMaps   = true;
            pDevDesc->lightMapMode     = D3DBLEND_SRCCOLOR;
            pDevDesc->lightMapInverted = false;
         } else {
            pDevDesc->colorLightMaps   = true;
            pDevDesc->lightMapMode     = D3DBLEND_INVSRCCOLOR;
            pDevDesc->lightMapInverted = true;
         }
      } else {
         debugBadCard("No color two-pass texturing  (Warning)");
        
         if ((((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCALPHA)    != 0) ||
              ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA) != 0)) &&
             ((lpD3DHWDeviceDesc->dpcTriCaps.dwTextureFilterCaps & D3DPTFILTERCAPS_LINEAR) != 0)) {

            debugBadCard("Card can support only mono lightmaps  (Warning)");
            pDevDesc->canDoTwoPass = true;
            if ((lpD3DHWDeviceDesc->dpcTriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCCOLOR) != 0) {
               pDevDesc->colorLightMaps   = false;
               pDevDesc->lightMapMode     = D3DBLEND_SRCALPHA;
               pDevDesc->lightMapInverted = false;
            } else {
               pDevDesc->colorLightMaps   = false;
               pDevDesc->lightMapMode     = D3DBLEND_INVSRCALPHA;
               pDevDesc->lightMapInverted = true;
            }
         } else {
            debugBadCard("Card cannot support mono lightmaps, Should support?  (Fatal)");
            pDevDesc->canDoTwoPass = false;
            success = false;
         }
      }
      
      // If we missed for any reason above, keep enumerating
      //
      if (success == false) {
         debugBadCard("Unusable card");

         // Prevent name from being deleted on device shutdown...
         //
         pDevDesc->devName = NULL;
         return D3DENUMRET_OK;
      } else {
         debugBadCard("Usable card");
      }

      // If we're here, then the device passed our requirements.  Mark it as
      //  valid, and set up the description.
      //
      pDevDesc->valid      = true;
      pDevDesc->deviceGUID = *lpGUID;
      memcpy(&pDevDesc->devDesc, lpD3DHWDeviceDesc, sizeof(D3DDEVICEDESC));
      
      // Set up the name of the device.  Note that no spaces are currently
      //  allowed...
      //
      Int32 nameLen = strlen(pDevDesc->devName) + 1;
      for (int i = 0; i < nameLen; i++) {
         if (pDevDesc->devName[i] == ' ')
            pDevDesc->devName[i] = '-';
      }
      
      //  We support only the first D3DDevice attached to each Direct3D
      // interface for now.  If we found a valid device above, we're done
      // enumerating.
      //
      return D3DENUMRET_CANCEL;
   } else {
      // Device is software, keep looking
      //
      return D3DENUMRET_OK;
   }
}


}; // namespace Direct3D
