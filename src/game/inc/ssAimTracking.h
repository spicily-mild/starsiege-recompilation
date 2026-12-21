#ifndef _SSAIMTRACKING_H_
#define _SSAIMTRACKING_H_

class SSAiTaskOwner;
class SimObject;
class Vehicle;
class Weapon;
class TimedTransition;

//
// ssAimTracking.h -- the aim-solution and heading-tracking cluster: computeAimSolutionInLocalSpace
// updateTrackedHeading and setAiTargetObject. The names are
// those ssVehicleTick.h and ssDetachMisc.cpp already declare. updateTrackedHeading's name describes
// only its last arm: most of it samples a snapshot object and derives linear and angular velocities.
// A NaN takes the arms of the `<` tests, as in the original: a NaN dt returns, and a NaN
// determinant leaves the matrix uninverted. The result of the dynamic cast in
// computeAimSolutionInLocalSpace is used without a null check, as in the original.
//
#include <types.h>
#include <ml.h>

// The immediates and masks the three functions use.
namespace SSAimTrackingConst
{
   // setAiTargetObject, the masks tested on target->[0x48].
   const Int32 kTgtMaskObject = 0x801200;           // picks the object arm
   const Int32 kTgtMaskFlag9E = 0x200000;
   const Int32 kTgtMaskShape  = 0x000200;
   const Int32 kTgtMaskShape2 = 0x801000;
}

// The original spellings are those of ssVehicleTick.h:303/305 and ssDetachMisc.cpp:95.
//
// Vehicle::computeAimSolutionInLocalSpace is declared in ssVehicleClass.h.
// `tag` is the caller's Point3F address and `z` is the value stored at
// the control's member and forwarded to setAiTargetPointClearingObject (the parameter names in
// ssDetachMisc.cpp are swapped relative to what the bytes do; the types are compatible).

// a byte: non-zero enables updateTrackedHeading's snapshot copy and suppresses its
// 300-tick phase clamp. It is the roster's saveGameLoaded at in the roster.

// ssDetachMisc.cpp:94: takes a matrix.
float  computeHeadingFromVector( const RMat3F *transform );

// three register arguments, no stack argument.

// (partDetach.cpp) and its caller from the order records.

// __fastcall, `this` only; called once, right after the task fields are set.

#endif
