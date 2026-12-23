//=================================================================================================
// ssTankSnapshot.h -- Tank::applyMovementSnapshotToTransform (defined in
// code/ssTankSnapshot.cpp).  The ghost's hard snap: updateTrackedHeading calls it on each of its
// reset arms, and it copies the last replicated snapshot into the live transform.
//=================================================================================================
#ifndef _SSTANKSNAPSHOT_H_
#define _SSTANKSNAPSHOT_H_
class Tank;
class Vehicle;

#include <sim.h>
#include <ml.h>

// Two paths.  A locally simulated tank with neither gate byte set keeps the heading
// of its live transform and takes only the snapshot position.  Every other tank takes the replicated
// heading as well, and also zeroes the three angle floats; those are
// three separate angles, not an angular-velocity Point3F.  Both paths build the matrix from an EulerF
// { 0, 0, heading }.  The snapshot velocity is deliberately not applied: the velocity is zeroed.
//
// Order is forced: makeMatrix overwrites the flags dword and the nine floats but not the position,
// so the position may be stored before it and the Matrix_HasTranslation bit (2) must be
// OR'd in after it.  The event posted at the end is the 0x24-byte transform event (type 0x401,
// sub-code 1 stored even when operator new returned null), and one TMat3F is passed by value.

// The result is left on the x87 stack and stored as a float.
float  computeHeadingFromVector( const RMat3F *transform );

#endif
