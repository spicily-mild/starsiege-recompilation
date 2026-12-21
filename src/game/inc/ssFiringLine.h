#ifndef _SSFIRINGLINE_H_
#define _SSFIRINGLINE_H_
class Vehicle;

//
// ssFiringLine.h -- isTargetInLineOfFire.
//
//     251 bytes, 65 instructions
//
// __fastcall, three register arguments and no stack arguments:
//
//     first register   the vehicle                      (this)
//     second register  const Point3F *  the point being shot at
//     third register   SimObjectId      the id the caller expects to be standing there
//
// Returns a bool.  Every return site reaches the same epilogue.
//
//     Inside selectionContains        -- not transcribed
//     Inside checkTargetInFiringLine  -- not transcribed
//
// and the second one is where the argument types come from rather than from the loads.  At
// the caller copies a Point3F it has just produced with getAimPointWorld into its own
// frame and passes its address as the second register, and the tracked target's id as the third -- the id is SimObject::id
// and the tracked target is the vehicle's, which inc/ssSubsysSensor.h already records under
// OffTracked604.  So the third argument is "the id of the object I think I am aiming at", not a
// mask or a flag.
//

#include <simBase.h>
#include <simContainer.h>
#include <simCollision.h>
#include <m_point.h>

//---------------------------------------------------------------------------------------------
// The three bits of the type word aimPointWorld branches on.
enum
{
   // Clear means "this object has no aim point"; the function writes the ZERO vector
   // and returns without reading anything else.
   //
   // BIT 16 IS application-SPECIFIC -- inc/simObjectTypes.h reserves shifts 12 and up for the game
   // -- so no engine header names it, and it is NOT named here beyond what this function does.
   // Its only other reader in this tree tests the opposite polarity: ssSubsysSensor.cpp:415
   // (original) and :652 (original) both require it clear on the tracked target
   // before sending an order event.  The two uses are recorded side by side rather than reconciled;
   // a single name covering both would be a guess dressed as a finding.
   SSFL_TypeAimPointGate  = 0x00010000,

   // Set -> the aim point is the DEFINITION's, put through the object's transform.
   //
   // This bit is not given an SSFL_ NAME: it is SimVehicleObjectType, (1 << 9) at
   // inc/simObjectTypes.h:24, and the body spells the ENGINE'S macro rather than a local alias.
   // inc/ssIntercept.h:181 arrives at the same reading from the other side, calling it
   // kMovementTypeBit because solveInterceptPoint takes a moving target's local aim point through
   // that same transform when it is set.  Engine header and original behaviour agree.

   // Tested only when SSFL_TypeVehicle is clear.  Set -> the aim point is the shape's
   // own centre, offset by the object's world position.  Bit 12, application-specific again and
   // with no other reader anywhere in the tree; named by what this function does with it.
   SSFL_TypeShapeCentreAim = 0x00001000
};

// definition + 0x110, a BYTE.  When it is non-zero the function returns TRUE immediately and casts
// no ray at all -- five instructions before the collision info is even
// constructed.
//
// Named by what this one function does with it. a definition carrying it never fails a
// firing-line test, which is what a turret or a weapon with no line-of-sight requirement would
// want.

//---------------------------------------------------------------------------------------------
// Takes the object and a Point3F *out, returns out.
//
// All four fields and all three bits are accounted for in the definition, and the enums above are
// what the reading turned into.
//
//     Inside selectionContains        -- not transcribed
//     Inside isTargetInLineOfFire     -- ssFiringLine.cpp:96
//     Inside checkTargetInFiringLine  --
Point3F aimPointWorld( SimObject *object );

//---------------------------------------------------------------------------------------------

#endif
