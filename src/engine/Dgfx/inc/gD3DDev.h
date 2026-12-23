#ifndef _H_GD3DDEV
#define _H_GD3DDEV

#include "gdevice.h"
#include "gdmanag.h"

class GFXSurface;
struct GFXDeviceDescriptor;

class GFXD3DDevice : public GFXDevice
{
protected:
   static bool d3dInitialized;
#if 0 //D3D5: the surface is the first member of every stock device (GFXSoftwareDevice::m_pSurface,
      // OGLDevice::m_pSurface, GFXGlideDevice::surface: device+0x3c). memstar/Nova's mem.dll reads it there
      // (canvas+0x144 -> device, +0x3c -> surface, +0x3c/+0x40 its size; mem.dll at 0x2f808): with deviceMinorId
      // there it read address 0x3c and the game crashed after "Mode: 640 x 480" (access violation).
   Int32  deviceMinorId;

   bool   restoreDisplay;

   GFXSurface *surface;
#else
   GFXSurface *surface;
   Int32  deviceMinorId;
   bool   restoreDisplay;
#endif

   bool setResolution(Point2I &res, GFXPalette *palette, DWORD flags, bool);

   // Must create a GFXD3DDevice through the ::create() method
   //
   GFXD3DDevice(Int32 deviceMinorId, HWND hApp,
                           HWND hSurface);
   ~GFXD3DDevice();
public:
   static void startup(HWND hWnd);
   static void shutdown();

   static GFXDevice* create(Int32 in_deviceMinorId, HWND hApp,
                                    HWND hSurface);
   static int        enumerateModes(GFXDeviceDescriptor *dev);

   bool enable(GFXPalette *palette, DWORD flags);
   void disable();

   bool setResolution(Point2I &res);
   bool modeSwitch(bool);

   void flip(const RectI *rect=NULL);
//D3D5: GFXDevice::lock now takes the lock mode, and isVirtualFS() is a new pure virtual
//   void lock();
   void lock(const GFXLockMode in_lockMode);
   bool isVirtualFS();
   void unlock();
   void messageSurface(const int in_argc, const char* in_argv[]);
   GFXSurface* getSurface();

   Int32 getDeviceId() {return GFX_D3D_DEVICE;}
};


#endif
