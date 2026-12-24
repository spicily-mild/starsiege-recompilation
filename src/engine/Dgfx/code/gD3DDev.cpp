//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#include "gd3ddev.h"
#include "gdmanag.h"
#include "gd3dsfc.h"
#include "console.h"      // D3D5: $pref::D3D::DesktopSize

using namespace Direct3D;

// D3D5: the resolution. Full screen runs at the desktop size, whatever size was asked, and
//  SetProcessDPIAware makes Windows report the true size. The stock 1.004 canvas asks 640 x 480
//  for every shell GUI and GoToShellRes writes the current size into SIM_FS_*, so the D3D device only ever
//  got 640 x 480, a 4:3 picture stretched over a wide screen. With
//  $pref::D3D::DesktopSize (default true) the device sets the display mode of the monitor's desktop size
//  (when the mode list has that size) whatever size the canvas asks, and keeps the surface when it is
//  already that size. The canvas code (stock bytes in this exe) is not changed. False = Dynamix's
//  behaviour (the asked size, closest mode).

// SetProcessDPIAware looked up at run time (Vista and later; the Borland 5.02 headers predate it): without
//  it Windows reports a 3440 x 1440 screen at 125 % as 2752 x 1152.
static void d3d5DpiAware()
{
   static bool s_done = false;
   if (s_done)
      return;
   s_done = true;
   typedef BOOL (WINAPI *DpiFn)(void);
   HMODULE user32 = GetModuleHandle("user32.dll");
   DpiFn fn = (user32 != NULL) ? (DpiFn)GetProcAddress(user32, "SetProcessDPIAware") : NULL;
   BOOL ok = (fn != NULL) ? fn() : FALSE;
   Direct3D::d3d5Log("SetProcessDPIAware: %s", fn == NULL ? "not in user32 (pre-Vista)" : (ok ? "done" : "FAILED"));
}

// the size of the monitor the window is on (MonitorFromWindow / GetMonitorInfoA, looked up at run time:
//  the Borland 5.02 headers predate them); without them the primary screen
static Point2I d3d5DesktopSize(HWND in_hWnd)
{
   struct D3d5MonInfo { DWORD cbSize; RECT rcMonitor; RECT rcWork; DWORD dwFlags; };
   typedef HANDLE (WINAPI *MonFromWndFn)(HWND, DWORD);
   typedef BOOL   (WINAPI *MonInfoFn)(HANDLE, D3d5MonInfo *);
   HMODULE user32 = GetModuleHandle("user32.dll");
   MonFromWndFn fromWnd = (user32 != NULL) ? (MonFromWndFn)GetProcAddress(user32, "MonitorFromWindow") : NULL;
   MonInfoFn    info    = (user32 != NULL) ? (MonInfoFn)GetProcAddress(user32, "GetMonitorInfoA") : NULL;
   if (fromWnd != NULL && info != NULL) {
      HANDLE mon = fromWnd(in_hWnd, 2 /* MONITOR_DEFAULTTONEAREST */);
      D3d5MonInfo mi;
      memset(&mi, 0, sizeof(mi));
      mi.cbSize = sizeof(mi);
      if (mon != NULL && info(mon, &mi) &&
          mi.rcMonitor.right > mi.rcMonitor.left && mi.rcMonitor.bottom > mi.rcMonitor.top)
         return Point2I(mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top);
   }
   return Point2I(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
}

bool GFXD3DDevice::d3dInitialized = false;

//------------------------------------------------------------------------------
// NAME 
//    void GFXD3DDevice::startup()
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
GFXD3DDevice::startup(HWND hWnd)
{
   AssertFatal(d3dInitialized == false, "Error, attempted to restart GFXD3DDevice");
   //D3D5, not here: d3d5DpiAware();
   // This runs at every start, before a renderer is chosen. setResolution calls it, so that
   //  Software, Glide and OpenGL keep the Windows scaling they have in Starsiege_4GB.exe.
   
   d3dInitialized = Direct3D::Surface::init(hWnd);
}


//------------------------------------------------------------------------------
// NAME 
//    void COPEAPI GFXD3DDevice::shutdown()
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
GFXD3DDevice::shutdown()
{
   if (d3dInitialized == true) {
      Direct3D::Surface::free();
   }
   
   d3dInitialized = false;
}




GFXD3DDevice::GFXD3DDevice(Int32 in_deviceMinorId, HWND hApp, HWND hSurface )
   : GFXDevice(hApp, hSurface)
{
   AssertFatal(d3dInitialized == true,
               "Error: Attempted to create GFXD3DDevice before calling ::startup()");
   
   surface        = NULL;
   deviceMinorId  = in_deviceMinorId;
   restoreDisplay = false;

   // Get the resolutions...
   //
   Vector<Direct3D::modeDescription> mdVector;
   Direct3D::Surface::getDeviceResolutions(in_deviceMinorId, &mdVector);
   resVector.setSize(mdVector.size());
   for (int i = 0; i < resVector.size(); i++) {
      resVector[i] = mdVector[i].res;
   }
   sortResolutions();
}



GFXD3DDevice::~GFXD3DDevice()
{
   if (enabled == true || surface != NULL)   // D3D5 release 2: setResolution makes a surface without setting enabled
      disable();
}


bool 
GFXD3DDevice::setResolution(Point2I &res, GFXPalette *io_pPalette, DWORD, bool)
{
   float gamma = -1.0f;

   // D3D5: D3D goes on the screen now. The game window is older than this call, as it was at startup(). Measured on
   //  Windows 11 at 125 %, dgVoodoo2 and system ddraw: the call works late, the desktop size turns from 2752 x 1152 to
   //  3440 x 1440, and DirectDraw objects made before it list the same modes and report the new size.
   d3d5DpiAware();

   // D3D5: the desktop size whatever size was asked ($pref::D3D::DesktopSize, see the top)
   Point2I asked = res;
   Point2I logical(-1, -1);   // D3D5: the size the game draws at, when smaller than the display
   if (Console == NULL || Console->getBoolVariable("$pref::D3D::DesktopSize", true)) {
      Point2I desk  = d3d5DesktopSize(clientWind);
      Point2I close = closestRes(desk);
      static Int32 s_askedX = -1, s_askedY = -1;   // one log line per new asked size
      bool inList = (close.x == desk.x && close.y == desk.y);
      //D3D5, before the shell was scaled: bool keep = inList && surface != NULL && currentSize.x == desk.x && currentSize.y == desk.y;
      // D3D5: the kept test reads the flip chain's size (currentSize may be the shell's 640x480 now)
      bool keep   = inList && surface != NULL &&
                    static_cast<Direct3D::Surface*>(surface)->d3d5Dead == false &&   // D3D5 release 2
                    static_cast<Direct3D::Surface*>(surface)->d3d5DisplayWidth()  == desk.x &&
                    static_cast<Direct3D::Surface*>(surface)->d3d5DisplayHeight() == desk.y;
      // D3D5: the shell's 640x480 (GoToShellRes/ForceToShellRes, esBasePlugin.cpp) is drawn at 640x480
      //  and scaled to the screen at flip (full height, 4:3 centred), so the shell's controls (laid out for 640x480)
      //  fill the screen as they do after a 640x480 mode change; $pref::D3D::ScaleShell false = not scaled (the shell
      //  laid out on the whole desktop size, its controls in the top-left 640x480)
      if (inList && asked.x == 640 && asked.y == 480 && (desk.x > 640 || desk.y > 480) &&
          (Console == NULL || Console->getBoolVariable("$pref::D3D::ScaleShell", true)))
         logical = asked;
      if (asked.x != s_askedX || asked.y != s_askedY) {
         Direct3D::d3d5Log("setResolution: asked %d x %d, desktop size %d x %d%s ($pref::D3D::DesktopSize)",
                           asked.x, asked.y, desk.x, desk.y,
                           !inList ? " NOT in the mode list: asked size used" :
                           (keep ? ", surface kept (already that size)" : ", used"));
         s_askedX = asked.x;
         s_askedY = asked.y;
      }
      if (inList) {
         res = desk;
         if (keep) {
            // D3D5: the drawn size follows the asked one on the kept surface
            Point2I draw = (logical.x > 0) ? logical : desk;
            static_cast<Direct3D::Surface*>(surface)->d3d5SetLogicalSize(draw.x, draw.y);
            res = currentSize = draw;
            if (io_pPalette)
               surface->setPalette(io_pPalette);
            return true;
         }
      }
   }

   // Modified from gglidedev.cpp & gsdevice.cpp
   //
   if (surface) {
      gamma = surface->getGamma();
      delete surface;
      surface = NULL;
   }
   res = closestRes(res);
   
   // D3D5: the mode's own depth (16, or 32 where the display offers that size in 32-bit only)
   Int32 bpp = Direct3D::Surface::getModeDepth(deviceMinorId, res.x, res.y);
   restoreDisplay = Direct3D::Surface::setDisplayMode(res.x, res.y, bpp, deviceMinorId);
   Direct3D::d3d5Log("setResolution: asked %d x %d, closest %d x %d x %d, display mode %s",
                     asked.x, asked.y, res.x, res.y, bpp, restoreDisplay ? "set" : "FAILED");
   AssertWarn(restoreDisplay == true, "Failed to set displayMode in GFXD3DDevice::setResolution");
   
   if (restoreDisplay) {
      surface = Direct3D::Surface::create(clientWind, res.x, res.y, deviceMinorId);
      AssertWarn(surface != NULL, "Unable to create surface in GFXD3DDevice::setResolution");
      Direct3D::d3d5Log("setResolution: surface %d x %d %s", res.x, res.y, surface ? "created" : "FAILED");
   }
   if (surface) {
      if (logical.x > 0) {   // D3D5
         static_cast<Direct3D::Surface*>(surface)->d3d5SetLogicalSize(logical.x, logical.y);
         res = logical;
      }
      currentSize = res;
      if (io_pPalette)
         surface->setPalette(io_pPalette);

      if (gamma > 0.0f)
         surface->setGamma(gamma);

      return true;
   } else {
      disable();
      // D3D5 release 2: a surface that draws nothing (see d3d5CreateDead). currentSize is left as it is: in the menu the
      //  canvas then asks for its 640x480 at once (GWCanvas::surfaceSwap), a second try that often succeeds
      surface = Direct3D::Surface::d3d5CreateDead(deviceMinorId, asked.x, asked.y);
      if (io_pPalette)
         surface->setPalette(io_pPalette);
      if (gamma > 0.0f)
         surface->setGamma(gamma);
      if (Console != NULL)
         Console->printf("Direct3D: the card refused the screen (%d x %d). Alt-Tab, or another renderer, tries again.", asked.x, asked.y);
      return false;
   }
}

GFXDevice* 
GFXD3DDevice::create(Int32 deviceMinorId, HWND hApp, HWND hSurface)
{
   return (new GFXD3DDevice(deviceMinorId, hApp, hSurface));
}


int 
GFXD3DDevice::enumerateModes(GFXDeviceDescriptor *dev)
{
   if (d3dInitialized == false)
      return 0;
      
   int numDevices = Direct3D::Surface::getNumDevices();
   int currDevice = 0;
   for (int i = 0; i < numDevices; i++) {
      if (Direct3D::Surface::describeDevice(i, &dev[currDevice]) == true) {
         currDevice++;
         
         // Sort the reported resolutions...
#if 0 //D3D5: resolutionList is ResSpecifier[] now (gdevice.h), compareResolution compares ResSpecifiers
         qsort(dev->resolutionList, dev->resolutionCount, sizeof(Point2I),
               compareResolution);
         dev->minSize = dev->resolutionList[0];
         dev->maxSize = dev->resolutionList[dev->resolutionCount - 1];
#else
#endif
#if 0 //D3D5 (follows the #if above): Dynamix sorted dev[0] for every device, but each D3D device
      // fills its own descriptor dev[currDevice]; with two or more D3D devices the others stayed unsorted
         qsort(dev->resolutionList, dev->resolutionCount, sizeof(ResSpecifier),
               compareResolution);
         dev->minSize = dev->resolutionList[0].res;
         dev->maxSize = dev->resolutionList[dev->resolutionCount - 1].res;
#else
         GFXDeviceDescriptor* pDesc = &dev[currDevice - 1];
         qsort(pDesc->resolutionList, pDesc->resolutionCount, sizeof(ResSpecifier),
               compareResolution);
         pDesc->minSize = pDesc->resolutionList[0].res;
         pDesc->maxSize = pDesc->resolutionList[pDesc->resolutionCount - 1].res;
#endif
      } else {
         // Error occurred, and device is invalid, do not increment currDevice
      }
   }

   numDevices = currDevice;
   return numDevices;
}


bool 
GFXD3DDevice::enable(GFXPalette *palette, DWORD flags)
{
   enabled = setResolution(currentSize, palette, flags, true);
   return enabled;
}


void 
GFXD3DDevice::disable()
{
   delete surface;
   surface = NULL;
   if (restoreDisplay)
      Direct3D::Surface::restoreDisplayMode(clientWind, deviceMinorId);

   enabled        = false;
   restoreDisplay = false;
}

bool 
GFXD3DDevice::setResolution(Point2I &res)
{
   // Modified from gglidedev.cpp
   //
   return (setResolution(res,
                         (surface != NULL) ? surface->getPalette() : NULL,
                         (surface != NULL) ? surface->getFlags() : GFX_DMF_RCLIP,
                         true));
}


bool 
GFXD3DDevice::modeSwitch(bool in_fullScreen)
{
   // From gglidedev.cpp
   if (in_fullScreen)
      isFullscr = true;
   return in_fullScreen;
}


void 
GFXD3DDevice::flip(const RectI *)
{
   if (surface)
      surface->flip();
}


#if 0 //D3D5: GFXDevice::lock takes the lock mode now
void 
GFXD3DDevice::lock()
{
   if (surface)
      surface->lock();
}
#else
//D3D5: as OGLDevice::lock, the mode passed on
void 
GFXD3DDevice::lock(const GFXLockMode in_lockMode)
{
   if (surface)
      surface->lock(in_lockMode);
}
#endif


//D3D5: new pure virtual of GFXDevice; as OGLDevice::isVirtualFS, never a virtual full screen
bool
GFXD3DDevice::isVirtualFS()
{
   return false;
}


void 
GFXD3DDevice::unlock()
{
   if (surface)
      surface->unlock();
}


GFXSurface* 
GFXD3DDevice::getSurface()
{
   return surface;
}


void 
GFXD3DDevice::messageSurface(const int   in_argc,
                             const char* in_argv[])
{
   Surface* pSurface = static_cast<Surface*>(surface);

   if (pSurface)
      pSurface->processMessage(in_argc, in_argv);
}

