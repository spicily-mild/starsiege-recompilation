//
// hercRegions.h -- Herc's small vtable overrides (defined in code/hercRegions.cpp): onRemove,
// onDeleteNotify, getClassRep, the kind code, the contact normal,
// the heading and the region remap thunk.  Herc has 33 overrides of Vehicle's
// 77-slot table; a slot that holds the same address in both tables is inherited.
//
// ~Herc is ~Tank with another vtable constant; the slot
// is ssFlNotDestroyed byte for byte, so neither is written again.  All routines are
// __fastcall with bare `ret`; return types follow Vehicle's body in the same slot.
//
#ifndef _SS_HERC_SLOTS_H_
#define _SS_HERC_SLOTS_H_
class Herc;
class Flyer;

#include <sim.h>
#include <ml.h>
// forward declarations (TF2b)
class Vehicle;
class SimManager;
class SimObject;

namespace SSHercSlotLayout
{
   // The kind-code slot's whole body loads 6 and returns.  Vehicle's answer is -1 and Flyer's
   // is 0; 6 is Herc's.  What the number means is not recovered.
   const Int32 SSHCKindCode            = 6;

   // the region thunk (37 bytes).  The mapping is not monotone.  The third
   // argument is never touched and arrives in a register.
   const Int32 SSHCRegionCode0         = -7;
   const Int32 SSHCRegionCode1         = -8;
   const Int32 SSHCRegionCode2         = -1;
}

// onRemove: calls the base first, then markForDelete( the herc's member ); no
// sound.  Flyer and Tank order the base call and the sound differently, so the three are not shared.
// onDeleteNotify: `if( member == obj ) member = 0;` and then a
// tail call of the base; it pairs with onRemove, which clears the field after asking for the delete.

// SSHercObject::getContactNormal().  It returns the
// address of the Point3F member (Vehicle's body returns a pointer to a popped stack frame
// holding {0,0,1}; that is not reproduced).
// Herc::getHeading() (herc.h): copies the 12-byte member to a
// temporary and loads its third float; keep the copy.
// SSHercObject::getRegionPoint, the remap thunk onto Vehicle::getRegionPoint.

#endif // _SS_HERC_SLOTS_H_
