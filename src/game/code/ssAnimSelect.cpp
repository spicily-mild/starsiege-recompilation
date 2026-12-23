//
// ssAnimSelect.cpp -- three members of the herc's animation-sequence family.
//
//    56 bytes,  18 insns, ret
//    254 bytes,  69 insns, ret
//    685 bytes, 181 insns, ret
//
// The last two names are inc/ssAnimRate.h's, not this file's: that batch declared both addresses
// before this one existed and its .cpp already calls them.  This file defines them.  One address,
// one spelling.
//
// This file carries the code and the gaps.
//
// Every offset and every constant below is followed by the va of the instruction it came from.
//
// The movement-mode dispatcher calls these routines through the native mode table.
#include <ssControlAxisQueries.h>
#include <ssAngles.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <herc.h>
#include <simGame.h>
#include <vehicleRenderImage.h>
#include <dustManager.h>
#include <footprints.h>
#include <ssFxDetail.h>
#include <ssDetailPreferences.h>
#include <simTerrain.h>
#include <soundFX.h>
#include <ssTags.h>
#include <ssAiManeuver.h>


// Herc::packAnimationStatus: the previous / current / next movement mode, 4 bits each.
enum { MovementModeTripleMask = 0xfff };

static inline TS::ShapeInstance::Thread *animThread( Herc *herc )
{
   return herc->animationThread;
}

static inline TS::ShapeInstance::Thread *modeThread( Herc *herc )
{ return herc->animationThread; }

#define SS_ANIM_TURN_THRESHOLD (0.01f)

// The herc's definition record, as the HercDefinition the herc's own creator built.
static inline const HercDefinition *hercDefinition( const Herc *herc ) { return static_cast< const HercDefinition * >( herc->vehicleDefinition ); }


//=============================================================================================
// --  ssArAdvanceAnimationAndResetRoot
//
// Written first because the other two both end in it.
//=============================================================================================
//@WRITTEN 0x004a0780 Herc::advanceAnimationAndResetRoot
void Herc::advanceAnimationAndResetRoot( Int32 sequence )
{

   // The two gates.  inc/ssMissionLoco.h:168 already carries this exact pair for another routine.
   if( destructionState )
      return;
   if( previewMode )
      return;

   if( sequence != -1 )
      animSetSequenceAndRate( sequence );

   if( threadTimeScale == 0.0f )
   {
      animationThread->setTimeScale( 1.0f );
   }
   else
   {
      animationThread
         ->setTimeScale( threadTimeScale );
   }

   animationThread
      ->AdvanceTime( snapshotTimeSlice.lastElapsed );

   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
   {
      animProcessTriggerFrames();

      esShapeInstance->animateRoot();
      esShapeInstance->commitDetailLevelAndUpdate();
   }
   else
   {
      esShapeInstance->animateRoot();
   }

   // the engine's inline identity stores, including both flag masks.
   esShapeInstance->fRootDeltaTransform.identity();
}


//@WRITTEN 0x004a0888 Herc::refreshAnimSequence
void Herc::refreshAnimSequence()
{
   const TS::Shape::Sequence &sequence = animThread( this )->getSequence();
   animThread( this )->SetSequence( animThread( this )->getSequence().getIndex( *shapeHandle ), animThread( this )->getPosition() * sequence.fDuration, true );
   nextMovementMode = movementMode;
}

// The unsigned switch ranges in the instructions select
// translation for modes 0..3,7,8 and quaternion heading for 4,5; all others fall
// Through to the cached per-mode rate.
//@WRITTEN 0x004a08d8 Herc::animSetSequenceAndRate
void Herc::animSetSequenceAndRate( Int32 sequence )
{
   animThread( this )->TransitionToSequence( sequence );
   const TS::Shape::Transition *transition;
   if( threadTimeScale >= 0.0f )
      transition = &animThread( this )->getForwardTransition();
   else
      transition = &animThread( this )->getBackwardTransition();
   if( transition == 0 )
      return;

   nextMovementMode = sequence;
   transitionAnimRate = 0.0f;
   switch( nextMovementMode )
   {
      case MoveWalk: case MoveRun: case MoveStand: case MoveCrouch: case MoveSprint: case MoveFalling:
      {
         const float distance = transition->fTransform.getTranslate().y;
         if( distance != 0.0f )
            transitionAnimRate = transition->fDuration / distance;
         break;
      }
      case MoveTurnSlow: case MoveTurnFast:
      {
         QuatF rotation;
         const float heading = headingFromQuaternion(
            &transition->fTransform.getRotate( &rotation ) );
         if( heading != 0.0f )
            transitionAnimRate = transition->fDuration / heading;
         break;
      }
   }
   if( transitionAnimRate == 0.0f )
      transitionAnimRate = modeInverseRate[ movementMode ];
}

// The 28-byte animation status record Herc::packUpdate writes raw: a 16-bit word of the three
// movement modes, the thread's state byte, a spare byte, the animation's float, the position, the
// sequence and the three transitions, from the thread's getStatus.  The thread's time scale (its
// second out-parameter) is fetched and not copied.
//@WRITTEN 0x004a0a0c Herc::packAnimationStatus
UInt8 *Herc::packAnimationStatus( UInt8 *out )
{
   SSPackedAnimStatus status;
   status.indices = ( previousMovementMode << 8 ) | ( movementMode << 4 ) | nextMovementMode;
   status.indices &= MovementModeTripleMask;

   // Thread::getStatus writes the position, sequence and three transitions straight into the record.  Original has no
   // null test: spawnIntoWorld always stores the thread before the first update is packed.
   int state;
   RealF timeScale;
   animationThread->getStatus( state, timeScale, status.position, status.sequence, status.transition,
                                     status.forwardTransition, status.backwardTransition );
   status.timeScale = threadTimeScale;
   status.state = (UInt8) state;
   *(SSPackedAnimStatus *) out = status;
   return out;
}

void Herc::applyPackedAnimationStatus( const SSPackedAnimStatus *rec )
{
   esShapeInstance->commitDetailLevelAndUpdate();

   // Three nibbles of the 16-bit word, stored 8, 4, 0
   previousMovementMode = ( rec->indices >> 8 ) & 0xf;
   movementMode = ( rec->indices >> 4 ) & 0xf;
   nextMovementMode =   rec->indices        & 0xf;

   // stable build: the record comes from the server's create packet.  setStatus indexes the shape's
   // sequences by `sequence` without a test, and in a transition state uses the transition pointers;
   // a stock server packs the thread's own state, so the sequence is in range and the state is one of the
   // four States.  The transitions: getStatus packs a junk index for a pointer that is null, and a pending
   // transition usually has only one of forward/backward set, so a junk index there is a normal stock record
   // (setStatus skips it); only InTransition needs its own `transition`.  A record outside that leaves the
   // thread on the sequence set above (stand) instead.
   const TS::Shape &shape = animationThread->getShape();
   bool valid = rec->sequence >= 0 && rec->sequence < shape.fSequences.size() &&
                rec->state >= TS::ShapeInstance::Thread::Invalid &&
                rec->state <= TS::ShapeInstance::Thread::InTransition;
   if( valid && rec->state == TS::ShapeInstance::Thread::InTransition )
      valid = rec->transition >= 0 && rec->transition < shape.fTransitions.size();
   if( valid )
      animationThread->setStatus( rec->state, 1.0f, rec->position, rec->sequence,
                               rec->transition, rec->forwardTransition,
                               rec->backwardTransition );
#line 183

   threadTimeScale = rec->timeScale;
}

// Commits the pending movement mode and puts the animation thread on it: the current mode takes the
// pending one and the pending takes the next.  With `restart` the sequence is set outright;
// otherwise it is set only when the thread's sequence index differs from the current mode.  Then
// the dead band on the speed against the definition, and the table row, the column chosen by a
// client/server bit.  The last instruction is an indirect call through the table.
//@WRITTEN 0x004a0b08 Herc::applyAnimSequenceChange
void Herc::applyAnimSequenceChange( bool restart )
{
   previousMovementMode = movementMode;
   movementMode = nextMovementMode;

   if( restart )
      animationThread->SetSequence( (int) movementMode, 0.0f, true );

   if( movementMode != animationThread->getSequence().getIndex( *shapeHandle ) )
      animationThread->SetSequence( (int) movementMode, 0.0f, true );

   zeroYawVelocityDeadBand();

   invokeMovementMode();
}

// server mode 2. The transition arm can reverse the current speed.
//@WRITTEN 0x004a0bf0 Herc::animMode2Server
void Herc::animMode2Server()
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
             targetSpeed != 0.0f )
            sequence = MoveWalk;
         else if( turn > SS_ANIM_TURN_THRESHOLD )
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

//@WRITTEN 0x004a0d98 Herc::animMode3Server
void Herc::animMode3Server()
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
         // The original computes this value and discards it.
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

//@WRITTEN 0x004a0e34 Herc::animMode9Server
void Herc::animMode9Server()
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
   threadTimeScale = 1.0f;
   advanceAnimationAndResetRoot( sequence );
}

//@WRITTEN 0x004a0e88 Herc::animMode8Server
void Herc::animMode8Server()
{
   yawVelocity = 0;
   threadTimeScale = 1.0f;
   advanceAnimationAndResetRoot( -1 );
}

//=============================================================================================
//
//   219 code bytes + a 4-byte 0.0f pool
//
//=============================================================================================
//
// Both threshold tests are `&&`, NOT `||`, and the lowering hides it. is
// threshold skips the return, so BOTH must be at-or-above.  Same shape /
// `&&`; that is the single easiest thing in this file to get backwards.
//
// Every compare is ordered: the unordered case falls to the not-taken arm -- the same rule inc/ssAnimRate.h section 4
// already documents for this class.  The last test is written as `>` rather than
// inverted for exactly that reason: a NaN fails `>`, so a NaN returns 0 and not the mode.
Int32 Herc::selectGaitStateFromMotion()
{
   // Mode zero AND the 0x10 flag -> state 2, before anything is read.
   if( movementMode == MoveWalk && testStatusFlagU( 0x10 ) )
      return 2;

   // "Standing still", by either of two spellings.
   if( targetSpeed == 0.0f
       || ( isGhost() && desiredSpeed == 0.0f ) )   // netFlags bit 0x2 = IsGhost
   {
      const Int32 mode = movementMode;

      if( mode == MoveWalk || mode == MoveStand )
         return 2;
   }

   // The higher threshold first, and it yields the larger state number.
   if( targetSpeed  >= gaitThresholdHigh
    && desiredSpeed >= gaitThresholdHigh )
      return 7;

   if( targetSpeed  >= gaitThresholdLow
    && desiredSpeed >= gaitThresholdLow )
      return 1;

   if( !( desiredSpeed > gaitThresholdLow ) )
      return 0;
   return movementMode;
}

//@WRITTEN 0x004a0f84 Herc::animComputeSequenceAndRate
void Herc::animComputeSequenceAndRate( float *rateOut, Int32 *sequenceOut )
{
   // The gait thresholds are indexed by movement mode from gaitThresholdLow.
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
         if( getManager()->getCurrentTime() - lastHardLandingTime > 0.5f )
         {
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
         }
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

//@ 0x004a1224
void Herc::animApplySelectedSequence()
{

   Int32 sequence = -1;

   float rate;

   animComputeSequenceAndRate( &rate, &sequence );

   // The product of an inverse speed (seconds per metre, inc/ssSequenceTimings.h:137) and a speed:
   // dimensionless, which is what a thread time scale must be.  See the header.
   threadTimeScale = rate * desiredSpeed;

   advanceAnimationAndResetRoot( sequence );
}


//@ 0x004a125c
void Herc::animMode1Server()
{
   Int32 sequence = -1;
   float rate;
   animComputeSequenceAndRate( &rate, &sequence );
   threadTimeScale = rate * desiredSpeed;
   advanceAnimationAndResetRoot( sequence );
}

//@ 0x004a1294
void Herc::animMode7Server()
{
   Int32 sequence = -1;
   float rate;
   animComputeSequenceAndRate( &rate, &sequence );
   threadTimeScale = rate * desiredSpeed;
   advanceAnimationAndResetRoot( sequence );
}

//=============================================================================================
// --  ssArSelectMovementAnimSequence
//=============================================================================================

//@WRITTEN 0x004a12cc Herc::selectMovementAnimSequence
void Herc::selectMovementAnimSequence()
{

   Int32 sequence = -1;
   float a = modeInverseRate[ 4 ];
   float b = yawVelocity;

   TS::ShapeInstance::Thread *thread = animationThread;

   // States, ts_shapeInst.h:222 -- see the header for why that is a second source and not a guess.
   switch( thread->getState() )
   {
      //---------------------------------------------------------------------------------------
      case TS::ShapeInstance::Thread::NoTransition:
      {
         if( nextMovementMode != movementMode )
         {
            // the pending mode with 2; neither arm changes state.
            if( nextMovementMode == MoveStand )
            {
            }
            applyAnimSequenceChange( false );
            return;
         }

         if( yawVelocity == 0.0f ||
             targetSpeed != 0.0f )
         {
            sequence = MoveStand;
            if( prevYawVelocity >= 0.0f )
               b = hercDefinition( this )->animAngle;
            else
               b = -hercDefinition( this )->animAngle;
         }
         else if( ( yawVelocity > 0.0f ?
                       yawVelocity : -yawVelocity )
                    > hercDefinition( this )->animAngle )
            sequence = MoveTurnFast;
         break;
      }

      //---------------------------------------------------------------------------------------
      case TS::ShapeInstance::Thread::TransitionPending:
      {
         // is 2+3 == 5.  Every other mode falls straight to the tail with sequence == -1.
         switch( nextMovementMode )
         {
         case MoveStand:
         {
            if( yawVelocity != 0.0f &&
                targetSpeed == 0.0f )
            {
               refreshAnimSequence();
               selectMovementAnimSequence();
               return;
            }
            if( prevYawVelocity >= 0.0f )
               b = hercDefinition( this )->animAngle;
            else
               b = -hercDefinition( this )->animAngle;
            break;
         }
         case MoveTurnFast:
         {
            // The refresh happens unless the yaw is both non-zero and past the
            // animation's own limit; in that one case the tail runs with sequence == -1.
            if( yawVelocity != 0.0f )
            {
               if( ( yawVelocity > 0.0f ?
                     yawVelocity : -yawVelocity )
                     > hercDefinition( this )->animAngle )
                  break;
            }
            refreshAnimSequence();
            selectMovementAnimSequence();
            return;
         }
         }
         break;
      }

      //---------------------------------------------------------------------------------------
      case TS::ShapeInstance::Thread::InTransition:
      {
         if( nextMovementMode == MoveStand
             && yawVelocity < hercDefinition( this )->minYawVelocity
             && -hercDefinition( this )->minYawVelocity < yawVelocity )
         {
            b = prevYawVelocity >= 0.0f ?
               hercDefinition( this )->animAngle :
               -hercDefinition( this )->animAngle;
         }

         a = transitionAnimRate;
         break;
      }

      //---------------------------------------------------------------------------------------
      default:
         break;
   }

   desiredSpeed = 0.0f;
   if( a == 0.0f )
   {
      if( prevYawVelocity > 0.0f )
         threadTimeScale = 1.0f;
      else
         threadTimeScale = -1.0f;
   }
   else
      threadTimeScale = a * b;
   advanceAnimationAndResetRoot( sequence );
}
#define SS_HERC_STEERING_RATE( herc ) \
   ( ( static_cast<const HercDefinition *>( ( herc )->vehicleDefinition )->steeringRateBase \
       + static_cast<const HercDefinition *>( ( herc )->vehicleDefinition )->steeringRateSlope \
         * ( ( ( herc )->forwardSpeed > 0.0f ? ( herc )->forwardSpeed : -( herc )->forwardSpeed ) \
             / static_cast<const HercDefinition *>( ( herc )->vehicleDefinition )->maxSpeed ) ) \
     * ( herc )->subsystemRates.steeringRate )

//@WRITTEN 0x004a1580 Herc::updateAnimChannelCommon
void Herc::updateAnimChannelCommon()
{
   Int32 sequence = -1;
   float value = modeInverseRate[ 5 ];
   float rate = yawVelocity;
   float capA, capB, capC, capD;            // one slot per copy of the steering-rate expression, in the original order
   switch( animationThread->getState() )
   {
   case TS::ShapeInstance::Thread::NoTransition:
      if( nextMovementMode != movementMode )
      {
         if( nextMovementMode == MoveStand )
            ;
         applyAnimSequenceChange( false );
         return;
      }
      if( yawVelocity == 0.0f || targetSpeed != 0.0f )
      {
         sequence = MoveStand;
         if( prevYawVelocity >= 0.0f )
         {
            capA = SS_HERC_STEERING_RATE( this );
            rate = capA < SS_DEGREES( 100.0 ) ? capA : SS_DEGREES( 100.0 );
         }
         else
         {
            capB = SS_HERC_STEERING_RATE( this );
            rate = -( capB < SS_DEGREES( 100.0 ) ? capB : SS_DEGREES( 100.0 ) );
         }
      }
      else if( !( ( yawVelocity > 0.0f ? yawVelocity : -yawVelocity )
                  > static_cast<const HercDefinition *>( vehicleDefinition )->animAngle ) )
         sequence = MoveTurnSlow;
      break;
   case TS::ShapeInstance::Thread::TransitionPending:
      switch( nextMovementMode )
      {
      case MoveStand:
         if( yawVelocity != 0.0f && targetSpeed == 0.0f )
         {
            refreshAnimSequence();
            updateAnimChannelCommon();
            return;
         }
         if( prevYawVelocity >= 0.0f )
         {
            capC = SS_HERC_STEERING_RATE( this );
            rate = capC < SS_DEGREES( 100.0 ) ? capC : SS_DEGREES( 100.0 );
         }
         else
         {
            capD = SS_HERC_STEERING_RATE( this );
            rate = -( capD < SS_DEGREES( 100.0 ) ? capD : SS_DEGREES( 100.0 ) );
         }
         break;
      case MoveTurnSlow:
         if( yawVelocity == 0.0f ||
             ( yawVelocity > 0.0f ? yawVelocity : -yawVelocity )
             > static_cast<const HercDefinition *>( vehicleDefinition )->animAngle )
         {
            refreshAnimSequence();
            updateAnimChannelCommon();
            return;
         }
         break;
      }
      break;
   case TS::ShapeInstance::Thread::InTransition:
      if( nextMovementMode == MoveStand &&
          yawVelocity < vehicleDefinition->minYawVelocity &&
          -vehicleDefinition->minYawVelocity < yawVelocity )
         rate = prevYawVelocity >= 0.0f
            ? static_cast<const HercDefinition *>( vehicleDefinition )->animAngle
            : -static_cast<const HercDefinition *>( vehicleDefinition )->animAngle;
      value = transitionAnimRate;
      break;
   }
   desiredSpeed = 0.0f;
   if( value == 0.0f )
   {
      if( prevYawVelocity > 0.0f )
         threadTimeScale = 1.0f;
      else
         threadTimeScale = -1.0f;
   }
   else
      threadTimeScale = value * rate;
   advanceAnimationAndResetRoot( sequence );
}

//@WRITTEN 0x004a1994 Herc::cacheSequenceTimings
void Herc::cacheSequenceTimings()
{
   TMat3F savedRootDelta = esShapeInstance->fRootDeltaTransform;
   animationThread = esShapeInstance->CreateThread();

   modeInverseRate[ 2 ] = 0.3f;
   modeInverseRate[ 3 ] = 1.0f;
   modeInverseRate[ 8 ] = 1.0f;
   snapshotTimeSlice.lastElapsed = 1.0f;
   threadTimeScale = 1.0f;
   mountRenderUpdateActive = 0;

   // Three calibration passes, written out as the original routine expands them: play the sequence for its whole
   // duration at time scale 1 with the root delta transform at identity, and keep duration / the root displacement it left (p.y).
   float duration0 = esShapeInstance->getShape().fSequences[ 0 ].fDuration;
   animationThread->setTimeScale( 1.0f );
   animationThread->SetSequence( 0, 0.0f, true );
   esShapeInstance->fRootDeltaTransform.identity();
   animationThread->AdvanceTime( duration0 );
   animationThread->UpdateSubscriberList();
   esShapeInstance->animateRoot();
   esShapeInstance->commitDetailLevelAndUpdate();
   modeInverseRate[ 0 ] = duration0 / esShapeInstance->fRootDeltaTransform.p.y;
   animationThread->SetTime( 0.0f );
   float duration1 = esShapeInstance->getShape().fSequences[ 1 ].fDuration;
   animationThread->setTimeScale( 1.0f );
   animationThread->SetSequence( 1, 0.0f, true );
   esShapeInstance->fRootDeltaTransform.identity();
   animationThread->AdvanceTime( duration1 );
   animationThread->UpdateSubscriberList();
   esShapeInstance->animateRoot();
   esShapeInstance->commitDetailLevelAndUpdate();
   modeInverseRate[ 1 ] = duration1 / esShapeInstance->fRootDeltaTransform.p.y;
   animationThread->SetTime( 0.0f );
   float duration7 = esShapeInstance->getShape().fSequences[ 7 ].fDuration;
   animationThread->setTimeScale( 1.0f );
   animationThread->SetSequence( 7, 0.0f, true );
   esShapeInstance->fRootDeltaTransform.identity();
   animationThread->AdvanceTime( duration7 );
   animationThread->UpdateSubscriberList();
   esShapeInstance->animateRoot();
   esShapeInstance->commitDetailLevelAndUpdate();
   modeInverseRate[ 7 ] = duration7 / esShapeInstance->fRootDeltaTransform.p.y;
   animationThread->SetTime( 0.0f );
   float duration4 = esShapeInstance->getShape().fSequences[ 4 ].fDuration;
   // / are x87 80-bit reals, 8 and 4 over a FLOAT32 pi (3.1415927f widened), not over pi: computed in long double.
   modeInverseRate[ 4 ] = ( 8.0L / (long double) SS_PI_F ) * duration4;
   float duration4Again = esShapeInstance->getShape().fSequences[ 4 ].fDuration;
   modeInverseRate[ 5 ] = ( 4.0L / (long double) SS_PI_F ) * duration4Again;
   esShapeInstance->fRootDeltaTransform = savedRootDelta;
   animationThread->SetSequence( 2, 0.0f, true );
   animationThread->SetPosition( 0.0f );
   animationThread->UpdateSubscriberList();

   clearedAtCache = 0;
   gaitThresholdLow = static_cast< HercDefinition * >( vehicleDefinition )->animSpeedSecond;
   gaitThresholdHigh = static_cast< HercDefinition * >( vehicleDefinition )->animSpeedThird;
   defMaxSpeed = vehicleDefinition->maxSpeed;

   esShapeInstance->animateRoot();
   esShapeInstance->commitDetailLevelAndUpdate();
   previousMovementMode = movementMode = nextMovementMode = MoveStand;

   if( isGhost() && packedStatusValid )
      applyPackedAnimationStatus( &packedStatus );
}


static inline bool isAlive( Vehicle *v ) { return !( v->destructionState != 0 || v->previewMode != 0 ); }

//@WRITTEN 0x004a1dc4 Herc::animProcessTriggerFrames
void Herc::animProcessTriggerFrames()
{
   int triggers[10];
   int count = esShapeInstance->findTriggerFrames( triggers, 10, false );
   int i = 0;
   int *trigger = triggers;
   for( ; i < count; ++i, ++trigger ) {
      switch( *trigger ) {
      case TriggerRightFoot:
      case TriggerLeftFoot:
         if( surfaceAltitude >= 3.0f )
            break;
         switch( footstepSurfaceType ) {
         case FootstepZed: {
            Sfx::Manager::PlayAt( getManager(), IDSFX_FOOTFALL_ZED, publishedTransform, Vector3F( 0, 0, 0 ) );
            break;
         }
         case FootstepTerrain: {
            if( isAlive( this ) &&
                !statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) &&
                ssFxSmokeDustDetail > 0.3f &&
                terrainMaterialType >= 0 ) {
               DustManager *dust = resolveEffectSubsystem( getManager() );
               if( dust ) {
                  Point3F point;
                  getMountedItemCenter( *trigger == TriggerRightFoot ? 10 : 11,
                                           &point.x, 0 );
                  point.z -= 0.5f;
                  dust->spawnPooledEffect( &point, terrainMaterialType,
                                          clientRenderImage->brightness );
               }
            }
            if( isAlive( this ) &&
                ssVehicleAnimationDetail > 0.0001f ) {
               Int32 region = *trigger == TriggerRightFoot ? 10 : 11;
               if( !footprints ) {
                  Box3F box;
                  getMountedItemBounds( region, &box );
                  float width = box.fMax.x - box.fMin.x;
                  float height = box.fMax.y - box.fMin.y;
                  footprints = new Footprints(
                     static_cast<const HercDefinition *>( vehicleDefinition )->footprintBitmapTag,
                     width, height );
                  getManager()->addObject( footprints );
                  deleteNotify( footprints );
               }
               Point3F point;
               getMountedItemCenter( region, &point.x, 0 );
               if( !terrainObject )
                  terrainObject = static_cast<SimTerrain *>(
                     getManager()->findObject( SimTerrainId ) );
               if( terrainObject ) {
                  CollisionSurface surface;
                  // The original call hands getSurfaceInfo the centre point itself: a Point3F begins with x, y.
                  if( terrainObject->getSurfaceInfo( reinterpret_cast<const Point2F &>( point ), &surface ) ) {
                     Point3F worldPoint = surface.position + terrainObject->getTransform().p;
                     if( !( fabs( double( worldPoint.z ) - getTransform().p.z ) >= 5.0f ) )
                        footprints->addFootprint(
                           worldPoint, surface.normal, getTransform() );
                  }
               }
            }
            Sfx::Manager::PlayAt( getManager(), IDSFX_FOOTFALL_TERRAIN, publishedTransform, Vector3F( 0, 0, 0 ) );
         }
         }
      }
   }
}

