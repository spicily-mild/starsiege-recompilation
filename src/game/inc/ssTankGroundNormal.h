#ifndef _SSTANKGROUNDNORMAL_H_
#define _SSTANKGROUNDNORMAL_H_
class Tank;
class Vehicle;

//
// ssTankGroundNormal.h -- Tank::sampleGroundNormalSmoothed (defined in
// code/ssTankLoco.cpp; declared in tank.h).  It publishes the Point3F ground normal at
// a Tank member and is the other half of Tank's collision close-out (Herc inlines the same work).
// __fastcall, no stack parameters: the vehicle and a read-only Point3F probe position
// (the caller passes &stepped.p, or the target transform's p), CL = a byte.
//
// Order of work: the normal defaults to +Z and the ground height to -1e30f; the terrain probe at
// a vehicle member (skipped when null) fills them on success only; a downward ray (mask 0x2000,
// root container 7, start z = pos.z + 5.0f, end -999.0f, detail field never written) is accepted
// when the hit is above the terrain OR the vehicle is below it, and its normal is rotated by the
// list's tWorld rotation through a 40-byte copy.  A negative z is negated alone (mirrored, not
// flipped).  Then, when the byte argument is 0 or a vehicle flag is set, the latch is cleared and
// the normal is stored unnormalised (the collision close-out passes 0); otherwise
// field = 0.8f * field + 0.2f * normal, renormalised with no epsilon.  The collision info's surface
// vector is destroyed on every path.
//

#include <sim.h>
#include <ml.h>

namespace SSTankGroundLayout
{
   enum Offsets
   {
      RootContainerId = 7,
      QueryMask       = 0x2000
   };
}

#endif
