#ifndef _SSTANKIMPACT_H_
#define _SSTANKIMPACT_H_
class Vehicle;
class Tank;

//
// ssTankImpact.h -- Tank::respondToImpact (a vtable slot of Tank; declared in
// tank.h, defined in code/ssTankImpacts.cpp).  Tank's collision routine dispatches it with code 2
// after a hard landing, through the receiver's own table.  It writes the impact timestamp at
// a Tank member and tail-calls Vehicle's own body with the same code.
//
// Per call: code 4 skips the velocity zeroing, otherwise the tank's three velocity members are zeroed; then
// three more members are cleared and the velocity's z is clamped to at most zero (a
// pointer select, so a negative zero survives); [0xcbc..0xcc4] is cleared.  The local-object test
// (SimGame::get() then getManager( 1 ) against the tank's manager) is made twice with opposite senses: the
// timestamp is refreshed only on the local object, and the sound and recoil block runs only on a
// ghost.  There the 1.5f re-impact window gates a call of a Tank virtual with the negated velocity (all
// three components, unlike the ground-normal uprighting, which negates z alone).  The switch
// is a sparse one compiled as one biased compare: codes 2 and 3 play SoundImpactA, code 4 plays
// SoundImpactB, each at the tank's position with a fresh zero velocity, guarded by manager->findObject( 0x15 )
// being non-null.  Herc's counterpart differs (timestamp, window 1.7f, two animation
// requests), so none of its numbers carry over.
//

#include <sim.h>
#include <ml.h>
#include <ssTags.h>

namespace SSTankImpactLayout
{
   enum Offsets
   {
      SfxSubsystemId   = 0x15,
      FlagLocalStamp   = 0x80
   };


   enum
   {
      SoundImpactA     = IDSFX_HITWALL,
      SoundImpactB     = IDSFX_HITVEHICLE
   };
}

#endif
