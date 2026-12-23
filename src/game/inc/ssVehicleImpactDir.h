//=================================================================================================
// ssVehicleImpactDir.h -- Vehicle::setImpactDirection (the base Vehicle's vtable slot
// shared by Herc and Flyer; Tank overrides it, see ssTankRecoil.h).
//=================================================================================================
//
// __fastcall, bare `ret`, the vehicle and a const Point3F * arrive in registers.  It slices the 40-byte RMat3F
// prefix out of the 52-byte transform in the vehicle, multiplies the caller's vector through it
// straight into the vehicle's impact direction (m_Point3F_RMat3F_mul, no temporary), normalises that field in place
// (m_Point3F_normalizef: no epsilon, so a zero input stays a signed zero) and calls setMaskBits with
// bit 17 (0x20000).  The register copy before the normalise is redundant and kept as the compiler
// emitted it.  Tank's override is this body with an extra EulerF yaw rotation and a second multiply.
//
#ifndef _SSVEHICLEIMPACTDIR_H_
#define _SSVEHICLEIMPACTDIR_H_
class Vehicle;

#include <ml.h>

namespace SSVehicleImpactDirLayout
{
   enum
      {
      MaskImpactDir    = 0x20000
      };
}

#endif
