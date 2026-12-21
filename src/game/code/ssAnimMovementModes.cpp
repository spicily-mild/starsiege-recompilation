#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ts_shapeInst.h>
#include <herc.h>
#include <ssAnimSelect.h>
#include <ssAnimRate.h>
#include <ssSequenceTimings.h>

static inline TS::ShapeInstance::Thread *modeThread( Herc *herc )
{ return herc->animationThread; }

#define SS_ANIM_TURN_THRESHOLD (0.01f)

// client mode 2 uses the squared snapshots and the shape-built bit.
//@WRITTEN 0x004a224c Herc::animMode2Client
void Herc::animMode2Client()
{
   Int32 sequence = -1;
   float rate = modeInverseRate[ 2 ];
   switch( modeThread( this )->getState() )
   {
      case TS::ShapeInstance::Thread::NoTransition:
      {
         if( nextMovementMode != MoveStand )
         {
            applyAnimSequenceChange( false );
            return;
         }
         const float turn = yawVelocity > 0.0f ?
            yawVelocity : -yawVelocity;
         if( desiredSpeed != 0.0f &&
             !IsZero( snapshotThrottle ) )
            sequence = MoveWalk;
         else if( turn > SS_ANIM_TURN_THRESHOLD &&
                  ( testGhostBit( 1 ) ||
                    !IsZero( snapshotSteer ) ) )
         {
            if( turn > static_cast<HercDefinition *>( vehicleDefinition )->animAngle )
               nextMovementMode = MoveTurnFast;
            else
               nextMovementMode = MoveTurnSlow;
            applyAnimSequenceChange( true );
            return;
         }
         if( testStatusFlagU( 0x10 ) )
            sequence = MoveCrouch;
         break;
      }
      case TS::ShapeInstance::Thread::TransitionPending:
         break;
      case TS::ShapeInstance::Thread::InTransition:
         switch( (UInt32) nextMovementMode )
         {
            case MoveWalk: case MoveRun: case MoveSprint:
               if( ( desiredSpeed < 0.0f && previousSpeed > 0.0f ) ||
                   ( desiredSpeed > 0.0f && previousSpeed < 0.0f ) )
                  desiredSpeed = -desiredSpeed;
         }
         rate = transitionAnimRate > 0.0f ?
            transitionAnimRate : -transitionAnimRate;
         break;
   }
   threadTimeScale = rate * desiredSpeed;
   advanceAnimationAndResetRoot( sequence );
}

//@WRITTEN 0x004a2454 Herc::animMode3Client
void Herc::animMode3Client()
{
   Int32 sequence = -1;
   float rate;
   switch( modeThread( this )->getState() )
   {
      case TS::ShapeInstance::Thread::NoTransition:
         if( nextMovementMode != MoveCrouch )
         {
            applyAnimSequenceChange( false );
            return;
         }
         if( !testStatusFlagU( 0x10 ) )
            sequence = MoveStand;
         break;
      case TS::ShapeInstance::Thread::TransitionPending:
         break;
      case TS::ShapeInstance::Thread::InTransition:
      {
         rate = transitionAnimRate > 0.0f ?
            transitionAnimRate : -transitionAnimRate;
         break;
      }
   }
   desiredSpeed = 0;
   acceleration = 0.0f;
   yawVelocity = 0;
   threadTimeScale = 1.0f;
   advanceAnimationAndResetRoot( sequence );
}

//@WRITTEN 0x004a24f0 Herc::animMode9Client
void Herc::animMode9Client()
{
   Int32 sequence = -1;
   float rate = modeInverseRate[ 9 ];   // frame-size guess: original reserves one dead float slot
   switch( modeThread( this )->getState() )
   {
      case TS::ShapeInstance::Thread::NoTransition:
         if( nextMovementMode != MoveLanded )
         {
            applyAnimSequenceChange( false );
            return;
         }
         sequence = MoveStand;
         break;
      case TS::ShapeInstance::Thread::TransitionPending: break;
      case TS::ShapeInstance::Thread::InTransition: break;
   }
   yawVelocity = 0;
   desiredSpeed = 0;
   lastDesiredVelocity.set();
   threadTimeScale = 1.0f;
   advanceAnimationAndResetRoot( sequence );
}

//@WRITTEN 0x004a255c Herc::animMode8Client
void Herc::animMode8Client()
{
   yawVelocity = 0;
   desiredSpeed = 0;
   lastDesiredVelocity.set();
   threadTimeScale = 1.0f;
   advanceAnimationAndResetRoot( -1 );
}

// The compute body again without the hard-landing guard (no caller in the image).  It chooses the next gait from
// the motion and eases the pending speed toward it the way animComputeSequenceAndRate does.
//@ 0x004a2594
void Herc::animComputeSequenceAndRateClient( float *rateOut, Int32 *sequenceOut )
{
   *sequenceOut = -1;
   *rateOut = modeInverseRate[ movementMode ];
   switch( animationThread->getState() )
   {
      case TS::ShapeInstance::Thread::NoTransition:
      {
         if( nextMovementMode != movementMode )
         {
            if( nextMovementMode == MoveStand )
               desiredSpeed = acceleration = 0.0f;
            applyAnimSequenceChange( false );
            return;
         }
         const Int32 next = selectGaitStateFromMotion();
         if( next == movementMode )
            break;
         *sequenceOut = next;
         if( next == MoveStand )
         {
            if( statusFlags.test( 0x10 ) )
               desiredSpeed = desiredSpeed > 0.0f
                  ? gaitThresholdLow : -gaitThresholdLow;
            else
               desiredSpeed = desiredSpeed > 0.0f
                  ? static_cast<const HercDefinition *>( vehicleDefinition )->animSpeedFirst
                  : -static_cast<const HercDefinition *>( vehicleDefinition )->animSpeedFirst;
         }
         else if( desiredSpeed > 0.0f &&
                  (&gaitThresholdLow)[ movementMode ] > (&gaitThresholdLow)[ next ] &&
                  !( desiredSpeed >= (&gaitThresholdLow)[ next ] ) )
            desiredSpeed = (&gaitThresholdLow)[ next ];
         break;
      }
      case TS::ShapeInstance::Thread::TransitionPending:
      {
         const Int32 next = selectGaitStateFromMotion();
         if( next != nextMovementMode )
         {
            refreshAnimSequence();
            animComputeSequenceAndRate( rateOut, sequenceOut );
            return;
         }
         if( nextMovementMode == MoveStand )
            desiredSpeed = previousSpeed;
         else if( desiredSpeed > 0.0f &&
                  (&gaitThresholdLow)[ movementMode ] > (&gaitThresholdLow)[ next ] &&
                  !( desiredSpeed >= (&gaitThresholdLow)[ next ] ) )
            desiredSpeed = (&gaitThresholdLow)[ next ];
         break;
      }
      case TS::ShapeInstance::Thread::InTransition:
         if( nextMovementMode == MoveStand )
            desiredSpeed = previousSpeed;
         *rateOut = transitionAnimRate > 0.0f
            ? transitionAnimRate : -transitionAnimRate;
         break;
      default:
         break;
   }
   if( targetSpeed > 0.0f && desiredSpeed > 0.0f &&
       !( desiredSpeed >= static_cast<const HercDefinition *>( vehicleDefinition )->animSpeedFirst ) )
      desiredSpeed = static_cast<const HercDefinition *>( vehicleDefinition )->animSpeedFirst;
}

// All three call the server compute body, then use the client speed.
//@WRITTEN 0x004a2814 Herc::animApplySelectedSequenceClient
void Herc::animApplySelectedSequenceClient()
{
   Int32 sequence = -1;
   float rate;
   animComputeSequenceAndRate( &rate, &sequence );
   threadTimeScale = rate * forwardSpeed;
   advanceAnimationAndResetRoot( sequence );
}

//@ 0x004a284c
void Herc::animMode1Client()
{
   Int32 sequence = -1;
   float rate;
   animComputeSequenceAndRate( &rate, &sequence );
   threadTimeScale = rate * forwardSpeed;
   advanceAnimationAndResetRoot( sequence );
}

//@ 0x004a2884
void Herc::animMode7Client()
{
   Int32 sequence = -1;
   float rate;
   animComputeSequenceAndRate( &rate, &sequence );
   threadTimeScale = rate * forwardSpeed;
   advanceAnimationAndResetRoot( sequence );
}
#include <ssVehicleDefClasses.h>


// The herc's definition record, as the HercDefinition the herc's own creator built.
// Two sites move the channel value as a DWORD, not as a float, and a third does the same with
// definition animAngle on the positive arm only.
static inline const HercDefinition *hercDefinition( const Herc *herc ) { return static_cast< const HercDefinition * >( herc->vehicleDefinition ); }


//=============================================================================================
// The three shared fragments
//=============================================================================================

//---------------------------------------------------------------------------------------------
// The speed dead-BAND.  Six sites, instruction-identical at all six:
//
//     inside is `speed < band && -band < speed`
//     outside is its negation
//
// Both compares are `<`, both unordered-true under this compiler, and a NaN speed therefore reads as
// inside.  See inc/ssAnimRate.h section 4 before changing either operator.
//
// The original reloads the herc's speed for the second compare; the conditions in the hubs name the
// definition at each use, which gives the same loads.
//---------------------------------------------------------------------------------------------
// The original abs: the operand is evaluated again in the arm that is taken, so the expression is not held in a local.
#define SS_AR_ABS( x ) ( ( x ) > 0.0f ? ( x ) : -( x ) )

// The steering rate the definition's forward-speed curve gives at the current speed, unsigned.
inline float Herc::clampedSteeringRate() const
{
   float f = ( hercDefinition( this )->steeringRateBase
               + hercDefinition( this )->steeringRateSlope
                 * ( SS_AR_ABS( forwardSpeed ) / hercDefinition( this )->maxSpeed ) )
             * subsystemRates.steeringRate;
   return ( f < SS_AR_RATE_CLAMP ) ? f : SS_AR_RATE_CLAMP;
}

//=============================================================================================
// PART 1 -- THE FIRST HUB (the 8/pi scaling of sequence 4)
//=============================================================================================
//
// Takes the Herc as its register argument.  No stack arguments.
//
// `sequence` is an outgoing argument of the tail call, not a dead local.  See inc/ssAnimRate.h
// section 3; this is the single most expensive thing to get wrong in this file.
// The locals are declared zeroed and assigned after: the 0.0f initialisers emit nothing but put 0.0f first in the pool.
//@WRITTEN 0x004a28bc Herc::updateRateScaledSeq4A
void Herc::updateRateScaledSeq4A()
{
   float       value    = 0.0f;
   Int32       sequence = -1;
   float       rate     = 0.0f;
   value = modeInverseRate[ 4 ];
   rate  = yawVelocity;

   //------------------------------------------------------------------------------------------
   // The selector is the thread's state (getState()), reached through the herc's animation thread pointer.  No
   // null test on the thread pointer -- loaded and dereferenced with nothing between.  Reproduced.
   //
   // Emitted as three decrement-and-branch tests, so the labels are 1, 2, 3 and everything else is the
   // default -- which falls straight into the tail with value, rate and sequence untouched.
   //------------------------------------------------------------------------------------------
   switch( animationThread->getState() )
   {
   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::NoTransition:
   //------------------------------------------------------------------------------------------
      //---------------------------------------------------------------------------------------
      // A pending state different from the current one is applied and the routine is over -- the tail is NOT
      // run, so the channel value keeps its previous value.
      //
      // The original also has a compare between the test and the call whose result nothing reads.  It is
      // not reproduced; it is recorded so its absence is not read as an oversight.
      //---------------------------------------------------------------------------------------
      if( nextMovementMode != movementMode )
      {
         if( nextMovementMode == MoveStand )          // the compare is emitted and nothing hangs off it (as in hercMovementMode.cpp)
            ;
         applyAnimSequenceChange( false );
         return;
      }

      //---------------------------------------------------------------------------------------
      // Outside the speed dead-band AND actually carrying some of the forcing value, force state 2 and
      // apply it.  MODE 1 is the only mode with that test; modes 2 and 3 force state 2 on the dead-band
      // alone (both go straight in).
      //
      // The test squares the value and compares against 1e-12f, so the threshold on the value itself is
      // 1e-6.  The compiler materialises the answer as a bool rather than branching on the flags, which is
      // why it is a named variable here.  The compare is true when unordered, so a NaN reads as "nearly
      // zero" and skips the forcing.
      //---------------------------------------------------------------------------------------
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         if( !IsZero( snapshotThrottle ) )
         {
            nextMovementMode = MoveStand;
            applyAnimSequenceChange( true );
            return;
         }
      }

      //---------------------------------------------------------------------------------------
      // A standing turn -- no yaw rate at all -- drives sequence 2 at the rate the definition's
      // forward-speed curve gives, signed by the turn direction.  The not-equal test is not taken when
      // unordered, so a NaN yaw rate lands here rather than in the else.
      //---------------------------------------------------------------------------------------
      if( yawVelocity == 0.0f )
      {
         sequence = MoveStand;

         rate = prevYawVelocity >= 0.0f ? clampedSteeringRate() : -clampedSteeringRate();
      }
      else
      {
         //------------------------------------------------------------------------------------
         // Differs from the other hub.
         //
         //     A  sequence 5 when |rate| >  limit
         //     B  sequence 4 when |rate| <= limit
         //
         // The predicate is inverted AND the constant differs.  Both are confirmed by mode 2, which dispatches
         // on 5 here and on 4 there, and whose restart guard is this test's negation in each case.
         // inc/ssAnimRate.h section 1 has the four-line table.
         //
         // The limit is the definition's field, not the herc's: the herc's field at the same offset is a
         // Point3F in a dozen headers here.
         //------------------------------------------------------------------------------------
         if( SS_AR_ABS( yawVelocity ) > hercDefinition( this )->animAngle )
            sequence = MoveTurnFast;
      }
      break;

   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::TransitionPending:
   //------------------------------------------------------------------------------------------
      //---------------------------------------------------------------------------------------
      // The dead-band alone forces state 2 here -- no forcing-value test, unlike mode 1.
      //---------------------------------------------------------------------------------------
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         nextMovementMode = MoveStand;
         applyAnimSequenceChange( true );
         return;
      }

      //---------------------------------------------------------------------------------------
      // Differs from the other hub.  The state is tested against 2, then against 5, so the two live states
      // are 2 and 5.  The other hub tests 2 twice, so its two are 2 and 4.  Any other state falls through
      // to the tail unchanged.
      //---------------------------------------------------------------------------------------
      switch( nextMovementMode )
      {
      case MoveStand:
         //------------------------------------------------------------------------------------
         // Restart the sequence when the Herc is yawing but targetSpeed (a Herc member whose role is
         // not recovered) has gone to zero.  One test leaves on rate == 0, the other leaves on that field
         // being non-zero, so the restart needs BOTH.  Both jumps land on the same target, which is what `&&`
         // gives.
         //------------------------------------------------------------------------------------
         if( yawVelocity != 0.0f && targetSpeed == 0.0f )
         {
            refreshAnimSequence();
            selectMovementAnimSequence();
            return;
         }

         //------------------------------------------------------------------------------------
         // Differs from the other hub, and this one is the 174 bytes.
         //
         //    A  takes the definition's yaw limit straight, signed by the turn direction.  The positive arm is
         //       an integer move and only the negative arm goes through the x87 to negate it.
         //    B  instead evaluates the full clamped derived rate, the same expression mode 1 uses, in two sign
         //       variants, and needs two more stack slots to do it.
         //
         // These are not two spellings of one thing.  A pins the rate to a constant from the definition; B
         // computes it from the current forward speed.
         //------------------------------------------------------------------------------------
         if( prevYawVelocity >= 0.0f )
            rate =  hercDefinition( this )->animAngle;
         else
            rate = -hercDefinition( this )->animAngle;
         break;

      case MoveTurnFast:
         //------------------------------------------------------------------------------------
         // Differs from the other hub.  Restart when the yaw rate has left the band that put the Herc in
         // state 5 in the first place.
         //
         //     A  restart unless |rate| >  limit
         //     B  restart unless |rate| <= limit
         //
         // Each is the negation of its own hub's mode-1 entry test above, which is the check that says both
         // were read the right way round.
         //
         // One test is true when unordered and the other false, so a NaN rate restarts on either path.
         // `restart` starts true for that reason.
         //------------------------------------------------------------------------------------
         if( yawVelocity == 0.0f || !( SS_AR_ABS( yawVelocity ) > hercDefinition( this )->animAngle ) )
         {
            refreshAnimSequence();
            selectMovementAnimSequence();
            return;
         }
         break;

      default:
         break;
      }
      break;

   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::InTransition:
   //------------------------------------------------------------------------------------------
      //---------------------------------------------------------------------------------------
      // Same dead-band forcing as mode 2, again with no forcing-value test.
      //---------------------------------------------------------------------------------------
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         nextMovementMode = MoveStand;
         applyAnimSequenceChange( true );
         return;
      }

      //---------------------------------------------------------------------------------------
      // A second dead-band, on the yaw rate this time and against a different definition field (the yaw
      // band, not the speed band).  Inside it the rate is pinned to +/- the yaw limit.
      //
      // Both compares skip the body when not less, i.e. `<` twice, so the whole test is unordered-true and
      // a NaN rate reaches the pinning.
      //---------------------------------------------------------------------------------------
      if( nextMovementMode == MoveStand )
      {
         if( yawVelocity < hercDefinition( this )->minYawVelocity && -hercDefinition( this )->minYawVelocity < yawVelocity )
         {
            rate = prevYawVelocity >= 0.0f ? hercDefinition( this )->animAngle : -hercDefinition( this )->animAngle;
         }
      }

      //---------------------------------------------------------------------------------------
      // Unconditional, and reached by the not-equal branch as well: mode 3 replaces the channel value with
      // the herc's stored value whatever the state was.  A DWORD move.
      //---------------------------------------------------------------------------------------
      value = transitionAnimRate;
      break;

   //------------------------------------------------------------------------------------------
   default:
   //------------------------------------------------------------------------------------------
      break;
   }

   if( value == 0.0f )
   {
      if( prevYawVelocity > 0.0f )
         threadTimeScale =  1.0f;
      else
         threadTimeScale = -1.0f;
   }
   else
   {
      threadTimeScale = value * rate;
   }

   advanceAnimationAndResetRoot( sequence );
}


//=============================================================================================
// PART 2 -- THE SECOND HUB (the 4/pi scaling of sequence 4)
//=============================================================================================
//
// Takes the Herc as its register argument.  No stack arguments.
//
// Written out in full rather than shared with part 1.  240 of its instructions normalise to
// part 1's, but five of the differences change behaviour and three of those are single-token
// changes -- an inverted condition code, a 5 that is a 4, a different callee.  A parameterised
// common body would carry five flags and would put those five decisions somewhere other than
// where the reader is looking for them.  The comments name every one at its site.
//
//@WRITTEN 0x004a2cf4 Herc::updateRateScaledSeq4B
void Herc::updateRateScaledSeq4B()
{
   float       value    = 0.0f;
   Int32       sequence = -1;
   float       rate     = 0.0f;
   value = modeInverseRate[ 5 ];
   rate  = yawVelocity;

   switch( animationThread->getState() )
   {
   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::NoTransition:
   //------------------------------------------------------------------------------------------
      // Identical to part 1's, including the unread compare.
      if( nextMovementMode != movementMode )
      {
         if( nextMovementMode == MoveStand )          // the compare is emitted and nothing hangs off it
            ;
         applyAnimSequenceChange( false );
         return;
      }

      // Identical to part 1's, including the forcing-value test that modes 2 and 3 lack.
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         if( !IsZero( snapshotThrottle ) )
         {
            nextMovementMode = MoveStand;
            applyAnimSequenceChange( true );
            return;
         }
      }

      // Identical to part 1's.
      if( yawVelocity == 0.0f )
      {
         sequence = MoveStand;

         rate = prevYawVelocity >= 0.0f ? clampedSteeringRate() : -clampedSteeringRate();
      }
      else
      {
         //------------------------------------------------------------------------------------
         // Differs from the other hub.  Here sequence 4 is chosen when the rate is above the limit, against
         // A's sequence 5 when it is not above.  Inverted predicate, different constant.  The compare is
         // unordered-FALSE, so a NaN rate sets sequence 4 here whereas the same NaN leaves A's sequence at -1.
         //------------------------------------------------------------------------------------
         if( SS_AR_ABS( yawVelocity ) <= hercDefinition( this )->animAngle )
            sequence = MoveTurnSlow;
      }
      break;

   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::TransitionPending:
   //------------------------------------------------------------------------------------------
      // Identical to part 1's.
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         nextMovementMode = MoveStand;
         applyAnimSequenceChange( true );
         return;
      }

      //---------------------------------------------------------------------------------------
      // Differs from the other hub.  The state is tested against 2 twice, so the two live states are 2 and
      // 4.  Part 1 tests 2 then 5, so its two are 2 and 5.
      //---------------------------------------------------------------------------------------
      switch( nextMovementMode )
      {
      case MoveStand:
         // The restart test itself is identical to part 1's...
         if( yawVelocity != 0.0f && targetSpeed == 0.0f )
         {
            refreshAnimSequence();
            //---------------------------------------------------------------------------------
            // Differs from the other hub.  This hub calls its own routine; part 1's calls another.  Each hub
            // continues into the routine bound to ITS OWN channel: this one reads the second channel at its
            // entry, the other reads the first.
            //---------------------------------------------------------------------------------
            updateAnimChannelCommon();
            return;
         }

         //------------------------------------------------------------------------------------
         // Differs from the other hub, and this is the whole 174-BYTE delta.
         // Part 1 assigns +/- the definition's yaw limit here.  This one evaluates the clamped derived rate
         // -- the same expression mode 1 uses -- and signs it.  A constant against a computation: not two
         // spellings of one thing.
         //------------------------------------------------------------------------------------
         if( prevYawVelocity >= 0.0f )
            rate = clampedSteeringRate();
         else
            rate = -clampedSteeringRate();
         break;

      case MoveTurnSlow:
         //------------------------------------------------------------------------------------
         // Differs from the other hub: the tail test here has the opposite sense of
         // part 1's.  As there, this is the negation of THIS hub's own
         // mode-1 entry test (|rate| <= limit), so the pair is internally consistent and the pair
         // in part 1 is consistent the other way.
         //------------------------------------------------------------------------------------
         if( yawVelocity == 0.0f || !( SS_AR_ABS( yawVelocity ) <= hercDefinition( this )->animAngle ) )
         {
            refreshAnimSequence();
            updateAnimChannelCommon();
            return;
         }
         break;

      default:
         break;
      }
      break;

   //------------------------------------------------------------------------------------------
   case TS::ShapeInstance::Thread::InTransition:
   //------------------------------------------------------------------------------------------
      // Identical to part 1's, to the byte.
      if( !( desiredSpeed < hercDefinition( this )->minSpeed && -hercDefinition( this )->minSpeed < desiredSpeed ) )
      {
         nextMovementMode = MoveStand;
         applyAnimSequenceChange( true );
         return;
      }

      if( nextMovementMode == MoveStand )
      {
         if( yawVelocity < hercDefinition( this )->minYawVelocity && -hercDefinition( this )->minYawVelocity < yawVelocity )
         {
            rate = prevYawVelocity >= 0.0f ? hercDefinition( this )->animAngle : -hercDefinition( this )->animAngle;
         }
      }

      value = transitionAnimRate;
      break;

   //------------------------------------------------------------------------------------------
   default:
   //------------------------------------------------------------------------------------------
      break;
   }

   if( value == 0.0f )
   {
      if( prevYawVelocity > 0.0f )
         threadTimeScale =  1.0f;
      else
         threadTimeScale = -1.0f;
   }
   else
   {
      threadTimeScale = value * rate;
   }

   advanceAnimationAndResetRoot( sequence );
}

