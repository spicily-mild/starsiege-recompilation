//
// ssAiStateNet.cpp -- transcribed from Starsiege.exe.
//
// THE "NETWORK" is a bayesian belief network, not the wire.  Nothing in these
// 2,048 bytes reads a BitStream, opens a record or consults a packet.
//
// This tu compiles and does not link, deliberately: every callee is defined in another file or in
// the engine, and a local stub would collide with it.
//
// IS THE CRT's cos and is called as one: the arguments pushed, called, and eight bytes cleaned up -- eight
// bytes of double on the stack and the caller cleaning up.
//

#include <ssAiStateNet.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>
#include <ssTaskController.h>
#include <campaignState.h>
#include <simShape.h>
#include <m_mul.h>
#include <math.h>
#include <BayesNet.h>
#include <esfObjectTypes.h>

// Layout evidence for the two SimMovement members the target arm reads: the transform
// (row 1 of its rotation) and the linear velocity.


//=============================================================================================
// The three names nothing defined (inc/ssAiStateNet.h:281-299), so the file's
// closure is the cluster's and the mode arm can call ssAiEvaluateStateNetwork.
//=============================================================================================

// hasEntryWithCode (a cur/max ratio), on the Damage byte base.  Defined once, by
// In; declared here, not
// re-spelled.

//---------------------------------------------------------------------------------------------
// A 192-byte routine (pool 0.0f,
// 1.0f).  It
// answers a float in ST0 from the object's own fields. :
//     flags = obj->type
//     !(flags & 0x10000)            -> 0.0f
//     flags & 0x200                 -> hasEntryWithCode( obj's damage, 0x40 )
//     flags & 0x1000:  obj's flag word bit 1 SET -> 0.0f
//                      sustainable > 0.0f    -> 1.0f - current / sustainable
//                      else                  -> 1.0f
//     otherwise                     -> 0.0f
// The strict > is false for a NaN, which takes the 1.0f arm; kept.
//---------------------------------------------------------------------------------------------
static inline bool shapeAlive( UInt32 f ) { return ( f & 2 ) == 0; }
//@WRITTEN 0x004bf208 objectHealthFraction
float objectHealthFraction( SimObject *arg )
{
   SimShape *shape = (SimShape *) arg;
   if( !shape->getType().test( SSTargetableObjectType ) )
      return 0.0f;

   if( shape->getType().test( 0x200 ) )
      return ( &( (Vehicle *) shape )->esDamageRecord )->hasEntryWithCode( 0x40 );

   if( shape->getType().test( 0x1000 ) )
   {
      if( shapeAlive( shape->m_shapeFlags ) )
      {
         if( !( shape->m_sustainableDamage > 0.0f ) )
            return 1.0f;
         return 1.0f - shape->m_currentDamage / shape->m_sustainableDamage;
      }
      return 0.0f;
   }
   return 0.0f;
}
