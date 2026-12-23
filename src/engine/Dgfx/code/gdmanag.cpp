#include "gdmanag.h"
#include "gsdevice.h"
#include "gglidedev.h"
#include "gSGLDev.h"
#include "gOGLDev.h"
#ifdef STARSIEGE_D3D5
#include "gD3DDev.h"
#endif
#include "gfxmetrics.h"
#include "types.h"
#include "windows.h"
#include "g_mem.h"

GFXDeviceDescriptor devList[ARBITRARY_MAX_DEVICES];
GFXDeviceManager manager;
int referenceCount = 0;

typedef GFXDeviceManager* DevManagerPtr;

// Note: DO NOT use DLLAPI in this declaration or in FreeDev..., as DLLAPI is
//  defined as empty for compiling dgfx...
// Note as well: )*!#&$)!&$_*& MSVC!
//
#ifdef GFX_DLL
extern "C" DevManagerPtr __declspec(dllexport) __cdecl
#else
DevManagerPtr
#endif
GetDeviceManager(HWND appWind)
{
   if(!referenceCount++) {
      GFXSoftwareDevice::startup(appWind);
      OGLDevice::startup(appWind);
#ifdef STARSIEGE_D3D5
      GFXD3DDevice::startup(appWind);
#endif
   }
   
   return(&manager);
}

#ifdef GFX_DLL
extern "C" void __declspec(dllexport) __cdecl 
#else
void
#endif
FreeDeviceManager()
{
   if(!--referenceCount) {
      GFXSoftwareDevice::shutdown();
      OGLDevice::shutdown();
#ifdef STARSIEGE_D3D5
      GFXD3DDevice::shutdown();
#endif
   }
}

void GFXDeviceManager::enumerateDevices(Int32 &deviceCount, GFXDeviceDescriptor *&deviceList)
{
   deviceCount = 0;
   deviceList = devList;

   if(GFXSoftwareDevice::enumerateModes(&devList[deviceCount]) == true) {
      deviceCount++;
   }
   if(GFXGlideDevice::enumerateModes(&devList[deviceCount]) == true) {
      deviceCount++;
   }
   if (OGLDevice::enumerateModes(&devList[deviceCount]) == true) {
      deviceCount++;
   }
#ifdef STARSIEGE_D3D5
   // one entry per usable Direct3D device, after the shipped devices so that their places in the list stay
   deviceCount += GFXD3DDevice::enumerateModes(&devList[deviceCount]);
#endif
}

GFXDevice* 
#ifdef STARSIEGE_D3D5
GFXDeviceManager::allocateDevice(Int32 deviceId, Int32 deviceMinorId,
#else
GFXDeviceManager::allocateDevice(Int32 deviceId, Int32 /*deviceMinorId*/,
#endif
                                 HWND appWind, HWND clientWind)
{
   switch(deviceId)
   {
      case GFX_SOFTWARE_DEVICE:
         return GFXSoftwareDevice::create(appWind, clientWind);
      case GFX_GLIDE_DEVICE:
         return GFXGlideDevice::create(appWind, clientWind);
      case GFX_OPENGL_DEVICE:
         return OGLDevice::create(appWind, clientWind);
#ifdef STARSIEGE_D3D5
      case GFX_D3D_DEVICE:
         return GFXD3DDevice::create(deviceMinorId, appWind, clientWind);
#endif
      default:
         AssertFatal(0, "Invalid device ID.");
         return NULL;
   }
}

//@WRITTEN 0x0063652c GFXDeviceManager::freeDevice
void 
GFXDeviceManager::freeDevice(GFXDevice *dev)
{
   delete dev;
}

GFXMetricsInfo* 
GFXDeviceManager::getMetrics()
{ 
   return &GFXMetrics;
}

//@WRITTEN 0x00636548 GFXDeviceManager::getPrefs
GFXPrefInfo* 
GFXDeviceManager::getPrefs()
{ 
   return &GFXPrefs;
}

//@WRITTEN 0x00636550 GFXDeviceManager::createMemSurface
GFXSurface* 
GFXDeviceManager::createMemSurface(GFXBitmap *bmp)
{
   return GFXMemSurface::create(bmp);
}

//@WRITTEN 0x00636558 GFXDeviceManager::freeMemSurface
void 
GFXDeviceManager::freeMemSurface(GFXSurface *sfc)
{
   delete sfc;
}
