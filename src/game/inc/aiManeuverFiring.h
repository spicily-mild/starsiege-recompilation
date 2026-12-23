#ifndef _SSAIMANEUVERB_H_
#define _SSAIMANEUVERB_H_
class Vehicle;

//---------------------------------------------------------------------------------------------
// aiManeuverFiring.h: the second half of the AI task / manoeuvre cluster.
// inc/ssAiManeuver.h is included, not edited: its
// layout namespaces and its declarations of the eight one-argument or float-returning members
// below are the contract ssAiManeuver.obj already carries as EXTDEFs, and they are matched
// exactly. What this header adds is what that one does not declare, or declares short.
//
// Calling convention:
// Borland __fastcall under -pr pushes its stack parameters left to right, so the LAST parameter is
// at the first stack slot.  Every stack order below was fixed from that and from the callee's own reads.
//---------------------------------------------------------------------------------------------

#include <ssAiManeuver.h>
#include <simEv.h>
#include <aiManeuverTasks.h>


//---------------------------------------------------------------------------------------------
// The three manoeuvre arms that read dl.  inc/ssAiManeuver.h:532/533/567 declares each with ONE
// parameter.  The prologues say otherwise, and dispatchManeuverByType forwards DL
// untouched.
// The one-argument overloads in inc/ssAiManeuver.h are defined nowhere; the dispatcher
// (arms 1-3) must pass `(UInt8) go` to these, as it does for
// arms 4-6, or ssAiManeuver.obj keeps three unresolved one-argument EXTDEFs.
//---------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------
// Transcribed here, not in the package list: the package's callees that nothing in the tree
// defined (the whole closure), 6,654 B in all.
//---------------------------------------------------------------------------------------------

// rollRandomWithinRange Draws from ssAiManeuverRandom.

// A line of fire: the start Point3F, then the end Point3F (24 bytes).
struct SSAiProbe
{
   Point3F start;
   Point3F end;                      // traceLineOfFireAtAngle writes it
};


// computeDistanceToContainerBounds code + 19 B pool, bare `ret`: a member of SSAiTaskOwner
// (inc/ssOnAddInit.h).


// traceLineOfFire takes a BYTE flag
// and a nullable pointer that
// receives the world start/end pair.  `segment` is start + end Point3F in the owner's space.

// evaluateFiringConeOverlap2D takes the owner
// Vehicle (not the task) and the other object.

// updateMaintainRangeTask takes a flag; the
// two floats are nearRange (150.0f from the forwarder; the lower bound)
// and farRange (350.0f; the upper bound).

// computeBearingToTarget code + 12 B pool, bare `ret`: a member of SSAiTaskOwner
// (ssOnAddInit.h).  The acos is returned in ST0 with no float store; Borland returns a `float` the
// same way, and the early `return 0.0f` is a 4-byte pool load.


//---------------------------------------------------------------------------------------------
// Other PACKAGES' and placed callees, declared at their existing spellings.
//---------------------------------------------------------------------------------------------

// the spelling inc/ssAimTracking.h already uses.

// The stack order is the
// original one: the third stack slot is the current index, the second the out object index, the first the out record index.
struct FormationDefinition;

// Placed, at their existing spellings (inc/ssLocoTerrain.h:427, inc/ssVehicleTick.h:307,
// inc/ssSquadOrder.h:113):

// ssAiManeuverRandom, from inc/ssAiManeuverDecl.h.

#endif
