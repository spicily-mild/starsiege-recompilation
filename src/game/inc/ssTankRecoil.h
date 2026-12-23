#ifndef _SSTANKRECOIL_H_
#define _SSTANKRECOIL_H_
class Tank;

//
// ssTankRecoil.h -- Tank::setImpactDirection (Tank's a vtable slot; defined in
// code/ssTankImpacts.cpp).  It takes one Point3F, rotates it by the object's rotation and then by
// the inverse of a yaw matrix built from Tank::hullHeading, normalises the result in place at
// the impact direction and marks the object dirty (mask 0x20000).  Vehicle's body, shared by
// Herc and Flyer, is the same without the yaw rotation.
//

#include <sim.h>
#include <ml.h>

namespace SSTankRecoilLayout
{
   enum Offsets
   {
      MaskImpactDir    = 0x20000
   };
}

// EulerF::makeMatrix fills an RMat3F, not a TMat3F, and clears Matrix_HasScale, so the
// inlined RMat3F::inverse() takes its transpose arm at run time; the source still calls inverse().
// The vehicle's transform is a TMat3F of which only the 40-byte RMat3F prefix is copied.  The normalise is
// m_Point3F_normalizef (no epsilon).

#include <tank.h>

#endif
