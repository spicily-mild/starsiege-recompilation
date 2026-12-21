//
// ssOnAddInit.cpp -- the two sub-objects Vehicle::onAdd allocates, recovered from Starsiege.exe.
//
// The object identification, the sizes and the setStateIfPermitted no-op are in
// inc/ssOnAddInit.h; this file is the bodies. TimedTransition and its SS_AXIS_STATE_* values come
// from inc/ssControlAxis.h.
//

#include <grdFile.h>
#include <simAction.h>


#include <ssControlAxisQueries.h>
#include <ssSpawnState.h>


// One control axis.
//
// The three mode records (modes0..2) and holdTimer are member-constructed before the body, in
// declaration order; each record's constructor is inlined, a flags dword plus a Point3F, and its
// duplicate leading store is a codegen artefact, so it is one clear per record here.
//
//@WRITTEN 0x00485008 TimedTransition::TimedTransition
TimedTransition::TimedTransition()
{
   state = SS_AXIS_STATE_IDLE;
   mode  = 0;

   unreadTailByte = 0;

   velocity = 0.0f;
   current  = 0.0f;
   sampleScale = 0.0f;

   // Timer::reset on the member just constructed; redundant (Timer::Timer ends by calling reset
   // itself) but present in the original.
   holdTimer.reset();

   latched   = 0;
   holdCount = 0;

   // target and velocityLimit are not written.
}


// The three mode-record setters below write modes[0], modes[2] and modes[1] respectively. Every
// mask is the same in all three: 0x10000 for the bool, then 0x20000 / 0x40000 / 0x80000 for the
// three components, each from `x != 0.0f`; the record bases (0x08, 0x18, 0x28) are the only
// difference. Each bit is rewritten, not ORed, so a call with a zero component clears the bit a
// previous call set. The call sites push the components in x, y, z order. The flags are a
// BitSet32 set from `on ? bit : 0`; the three stores come first, then the bits in the order
// flag, x, y, z.

// Sets the argument bit in the three records and stores the two floats. The records are visited
// as modes[2], modes[1], modes[0], so the sequence is written out rather than looped. The callers
// push floats (1.0f then 2.3f); the parameters are in call-site push order.
void TimedTransition::initModeFlags( bool flag, float pushedFirst, float pushedSecond )
{
   // ssControlAxis.h declares both fields as UInt32 with the type unestablished; the callers
   // push floats, so they are written as floats.
   sampleScale = pushedFirst;
   velocityLimit = pushedSecond;

   modes2.flags.set( SSAxisLayout::BitArg, flag );
   modes1.flags.set( SSAxisLayout::BitArg, flag );
   modes0.flags.set( SSAxisLayout::BitArg, flag );
}

//@WRITTEN 0x00485110 TimedTransition::setMode0Vector
void TimedTransition::setMode0Vector( bool flag, float x, float y, float z )
{
   modes0.v[0] = x;
   modes0.v[1] = y;
   modes0.v[2] = z;
   modes0.flags.set( SSAxisLayout::BitArg, flag );
   modes0.flags.set( SSAxisLayout::BitX, x != 0.0f );
   modes0.flags.set( SSAxisLayout::BitY, y != 0.0f );
   modes0.flags.set( SSAxisLayout::BitZ, z != 0.0f );
}

//@WRITTEN 0x004851dc TimedTransition::setMode2Vector
void TimedTransition::setMode2Vector( bool flag, float x, float y, float z )
{
   modes2.v[0] = x;
   modes2.v[1] = y;
   modes2.v[2] = z;
   modes2.flags.set( SSAxisLayout::BitArg, flag );
   modes2.flags.set( SSAxisLayout::BitX, x != 0.0f );
   modes2.flags.set( SSAxisLayout::BitY, y != 0.0f );
   modes2.flags.set( SSAxisLayout::BitZ, z != 0.0f );
}


//@WRITTEN 0x004852a8 TimedTransition::setMode1Vector
void TimedTransition::setMode1Vector( bool flag, float x, float y, float z )
{
   modes1.v[0] = x;
   modes1.v[1] = y;
   modes1.v[2] = z;
   modes1.flags.set( SSAxisLayout::BitArg, flag );
   modes1.flags.set( SSAxisLayout::BitX, x != 0.0f );
   modes1.flags.set( SSAxisLayout::BitY, y != 0.0f );
   modes1.flags.set( SSAxisLayout::BitZ, z != 0.0f );
}
class Vehicle;

// The zero test is on the square: both functions compute `value * value` and compare it against
// 1e-12f, so the threshold on the value itself is 1e-6; `fabs(v) < 1e-6f` would differ near the
// boundary.
#define SS_AXIS_EPSILON_SQ    1e-12f   // a pool literal
#define SS_AXIS_DEFAULT_WIDTH 0.25f    // a literal

// The timed-transition rate, initialised to 0.002f. It is a variable rather than a literal
// because nothing found writes it but a reader off a nearby global cannot be excluded.
float gSSTimedTransitionRate = 0.002f;

// The entry point: three routes, chosen by the low byte of the mode word. Bit 0x02 clamps the
// value and rests the axis, 0x04 advances the timed transition, otherwise the value is clamped
// and goes through the dead zone.
//
// The 0x08 flag is inverted at the call: the argument handed to resetAxisToRestPosition is 1
// when the bit is clear, so setting bit 3 suppresses the hold counting.
//
// The timed arm does not clamp its input. advanceTimedTransition clamps its result anyway, so
// clamping here too would differ exactly where the step is large; the omission is preserved.
//
// The clamp is Borland's <stdlib.h> max/min templates inlined at each site, max( min( value,
// 1.0f ), -1.0f ); a macro, because each site builds its own two constants and selects by
// address. A NaN is driven to -1.0f by the lower test.
#define SS_AXIS_CLAMP_UNIT( v )   max( min( ( v ), 1.0f ), -1.0f )

//@WRITTEN 0x00485374 TimedTransition::applyClampedAxisValue
void TimedTransition::applyClampedAxisValue( Int32 inputMode, float value )
{
   // Stable build (memstar hudMovementInput, ExeFixes.cpp:1372, 1.004 0x4875e8 in fn 0x4875ac = this function; 1.004 0x4877f3 in
   // fn 0x4877e8 = advanceTimedTransition and 0x487c6c = resetTimedTransition get the same test): the callers reach the axis through
   // the vehicle's controlAxes[] pointers, which are null while there is no player object. Nothing to move then.
   if( this == 0 )
      return;
#line 135
   if( inputMode & SS_AXIS_INPUT_TO_REST )
   {
      // The argument is 1 when bit 3 is clear.
      resetAxisToRestPosition( ( inputMode & SS_AXIS_INPUT_NO_TALLY ) == 0,
                               SS_AXIS_CLAMP_UNIT( value ) );
   }
   else if( inputMode & SS_AXIS_INPUT_TO_TIMED )
   {
      advanceTimedTransition( value );         // deliberately unclamped
   }
   else
   {
      applyAxisDeadZone( SS_AXIS_CLAMP_UNIT( value ) );
   }
}

// Moves the axis toward rest: selects mode record 0, then either starts seeking a non-zero
// sample or settles into the state the record's flags ask for.
//
// The latch is taken only when leaving record 1, not on every mode change; applyAxisDeadZone,
// which selects record 1, is the one that consumes it.
//
// The hold counter is a reference count: a non-zero sample increments it, a zero sample
// decrements it (floored at zero) and nothing further happens unless it reached zero, so the
// axis returns to rest when the last of several holds is released.
//
// The `state != 1` guard: state 8 requires the state not to be 1. Only the 0x10000-set path
// also clears `current`; the other settle arm does not. As in the original. A NaN square takes the
// near-zero arm.
//
// axisNearZero is `value*value < 1e-12f` as a bool; the mode record's flags are a BitSet32.
static inline bool axisNearZero( float value ) { return value * value < SS_AXIS_EPSILON_SQ; }

void TimedTransition::resetAxisToRestPosition( bool countHold, float value )
{
   if( mode != &modes(0) )
   {
      if( mode == &modes(1) )
      {
         latched    = 1;
         latchValue = current;
      }

      mode     = &modes(0);
      velocity = 0.0f;
   }

   if( axisNearZero( value ) )
   {
      if( countHold )
      {
         holdCount--;
         if( holdCount < 0 )
            holdCount = 0;

         if( holdCount != 0 )
            return;                                 // another hold is still outstanding
      }

      if( modes(0).flags.test( SS_AXIS_MODE_BIT16 ) )
      {
         if( modes(0).flags.test( SS_AXIS_MODE_BIT18 ) )
         {
            state  = SS_AXIS_STATE_RETURNING;
            target = 0.0f;
         }
         else
         {
            state    = SS_AXIS_STATE_IDLE;
            velocity = 0.0f;
            current  = 0.0f;                     // only this arm clears current
            target   = 0.0f;
         }
      }
      else
      {
         if( state != SS_AXIS_STATE_IDLE &&
             modes(0).flags.test( SS_AXIS_MODE_BIT18 ) )
         {
            state = SS_AXIS_STATE_BRAKING;
         }
         else
         {
            state    = SS_AXIS_STATE_IDLE;
            velocity = 0.0f;
            target   = 0.0f;                     // and not current
         }
      }
   }
   else
   {
      state  = SS_AXIS_STATE_SEEKING;
      target = value;                            // the sample becomes the target

      if( countHold )
         holdCount++;
   }
}

// Selects mode record 1 and applies a sample with a dead zone.
//
// The dead zone is measured from the latched value, not from zero: after a jump or a reset the
// axis ignores the stick until it has moved `latchWidth` away from where it was, so a stick left
// resting off-centre does not drag the axis back. The latch clears only on a strict
// exceedance (equality and NaN keep it); the difference is computed in double.
//
// The near-zero test is evaluated twice and the second is not redundant: the first is guarded by
// `mode != &modes(1)` and only decides whether to return early; the second picks the arm. Hoisting
// it into one `if` would return, instead of setting state, for a near-zero sample arriving while
// record 1 is already selected.
//
// The flag test is bit 16 only, unlike resetAxisToRestPosition, which tests bits 16 and 18 on
// record 0.
void TimedTransition::applyAxisDeadZone( float value )
{
   if( latched )
   {
      if( fabs( value - latchValue ) > latchWidth )
         latched = 0;
      else
         return;
   }

   if( mode != &modes(1) && value * value < SS_AXIS_EPSILON_SQ )
      return;

   mode = &modes(1);

   if( axisNearZero( value ) )                    // the second test
   {
      if( modes(1).flags.test( SS_AXIS_MODE_BIT16 ) )
      {
         state  = SS_AXIS_STATE_RETURNING;
         target = 0.0f;
      }
      else
      {
         state    = SS_AXIS_STATE_IDLE;
         velocity = 0.0f;
         target   = 0.0f;
      }
   }
   else
   {
      state   = SS_AXIS_STATE_IDLE;
      current = value;
   }
}

// Selects mode record 2 and steps `current` by delta * gSSTimedTransitionRate, clamped to
// [-1, 1]. The argument is not a time: the caller clamps the event's float to [-1, 1], multiplies
// it by 300.0f and passes that, so the composed step is value * 0.6 per event; whether 300 and
// 0.002 are a rate and a frame time or one tuning constant split in two is not known, hence the
// name `delta`. A NaN ends at -1.0f. The result is stored to the float and reloaded before the
// clamp, so the clamped value is already rounded to single precision. The axis pointer is not
// tested for null.
//
//@WRITTEN 0x004855b0 TimedTransition::advanceTimedTransition
void TimedTransition::advanceTimedTransition( float delta )
{
   // Stable build (memstar hudMouseInput, ExeFixes.cpp:1356, 1.004 0x4877f3 in fn 0x4877e8 = this function): null axis, no player object.
   if( this == 0 )
      return;
#line 295
   mode     = &modes(2);
   state    = SS_AXIS_STATE_IDLE;
   velocity = 0.0f;

   current = delta * gSSTimedTransitionRate + current;

   const float v = current;                      // reloaded as a float

   current = ( v >= 1.0f ) ? 1.0f : ( ( v <= -1.0f ) ? -1.0f : v );
}

//@WRITTEN 0x0048561c TimedTransition::advanceAxisServo
void TimedTransition::advanceAxisServo()
{
#define SS_AXIS_VELOCITY ( velocity )
   float  accel    = 0.0f;
   float  dt       = (float) holdTimer.getElapsed();
   holdTimer.reset();

   if( mode == 0 )
      return;

   float dir;
   if( target == current )
      dir = 0.0f;
   else
      dir = ( target > current ) ? 1.0f : -1.0f;

   switch( state )
   {
      default:
      case SS_AXIS_STATE_IDLE:
         return;

      case SS_AXIS_STATE_SEEKING:
      {
         SSControlAxisMode *m = mode;
         if( m->flags.test( 0x00020000 ) )
         {
            if( dir * SS_AXIS_VELOCITY < 0.0f )
               accel = ( m->v[0] + m->v[1] ) * dir;
            else
               accel = dir * m->v[0];
         }
         else if( m->flags.test( 0x00080000 ) )
            SS_AXIS_VELOCITY = dir * m->v[2];
         else
         {
            SS_AXIS_VELOCITY = 0.0f;
            current = target;
            state = SS_AXIS_STATE_IDLE;
         }
         break;
      }

      case SS_AXIS_STATE_RETURNING:
      {
         SSControlAxisMode *m = mode;
         if( m->flags.test( SS_AXIS_MODE_BIT18 ) )
         {
            if( dir * SS_AXIS_VELOCITY < 0.0f )
               accel = ( m->v[0] + m->v[1] ) * dir;
            else
               accel = dir * m->v[1];
         }
         else if( m->flags.test( 0x00080000 ) )
            SS_AXIS_VELOCITY = dir * m->v[2];
         else
         {
            SS_AXIS_VELOCITY = 0.0f;
            current = 0.0f;
            state = SS_AXIS_STATE_IDLE;
         }
         break;
      }

      case SS_AXIS_STATE_BRAKING:
      {
         accel = -SS_AXIS_VELOCITY / dt;
         const float limit = mode->v[1];
         accel = ( accel >= limit ) ? limit
               : ( ( -limit >= accel ) ? -limit : accel );
         break;
      }
   }

   if( accel != 0.0f )
   {
      const float step = SS_AXIS_VELOCITY * dt + 0.5f * accel * dt * dt;
      if( ( state == SS_AXIS_STATE_SEEKING || state == SS_AXIS_STATE_RETURNING )
          && fabs( current - target ) < fabs( step ) )
      {
         state   = SS_AXIS_STATE_IDLE;
         current = target;
      }
      else
         current = step + current;

      if( state == SS_AXIS_STATE_BRAKING && fabs( SS_AXIS_VELOCITY ) < fabs( accel * dt ) )
      {
         state     = SS_AXIS_STATE_IDLE;
         SS_AXIS_VELOCITY     = 0.0f;
         holdCount = 0;
      }
      else
         SS_AXIS_VELOCITY = accel * dt + SS_AXIS_VELOCITY;

      const float v     = SS_AXIS_VELOCITY;
      const float limit = velocityLimit;
      SS_AXIS_VELOCITY = ( v >= limit ) ? limit : ( ( -limit >= v ) ? -limit : v );
   }
   else if( SS_AXIS_VELOCITY != 0.0f )
   {
      const float v     = SS_AXIS_VELOCITY;
      const float limit = velocityLimit;
      SS_AXIS_VELOCITY = ( v >= limit ) ? limit : ( ( -limit >= v ) ? -limit : v );
      current = SS_AXIS_VELOCITY * dt + current;
   }

   if( current >= 1.0f || current <= -1.0f )
   {
      state = SS_AXIS_STATE_IDLE;
      SS_AXIS_VELOCITY = 0.0f;
   }
   const float c = current;
   current = ( c >= 1.0f ) ? 1.0f : ( ( c <= -1.0f ) ? -1.0f : c );
}

// Places the axis at the target and latches the dead zone around the value it left: a jump
// rather than a transition.
// No null test: callers that can see a null axis test it themselves. The snapshot of `current`
// is taken before it is overwritten; the other way round would latch the new target.
//
//@WRITTEN 0x004859bc TimedTransition::start
void TimedTransition::start( float targetValue, float width )
{
   state      = SS_AXIS_STATE_IDLE;
   latched    = 1;
   latchValue = current;
   latchWidth = width;
   velocity   = 0.0f;
   current    = targetValue;
   target     = targetValue;
}

// Retargets the axis. When the target equals `current` it is a jump (TimedTransition::start),
// and the caller's width is discarded in favour of the default 0.25f; otherwise it selects mode
// record 0, seeks the target, and latches with the caller's width, leaving `current` alone. No null
// test. A NaN target takes the equal arm, as `==` compiles here.
//
//@WRITTEN 0x004859ec TimedTransition::retarget
void TimedTransition::retarget( float targetValue, float width )
{
   if( targetValue == current )
   {
      start( targetValue, SS_AXIS_DEFAULT_WIDTH );
      return;
   }

   mode       = &modes(0);
   state      = SS_AXIS_STATE_SEEKING;
   target     = targetValue;
   latched    = 1;
   latchValue = current;
   latchWidth = width;
}

void TimedTransition::resetTimedTransition()
{
   // Stable build (memstar vehicleCrouchInput, ExeFixes.cpp:1391, 1.004 0x487c6c = this function): null axis, no player object.
   if( this == 0 )
      return;
#line 464
   if( mode == &modes(0) )
      holdCount = 0;

   state      = SS_AXIS_STATE_IDLE;
   latched    = 1;
   latchValue = current;
   latchWidth = SS_AXIS_DEFAULT_WIDTH;
   velocity   = 0.0f;
   current    = 0.0f;
   target     = 0.0f;

   holdTimer.reset();
}

#undef SS_AXIS_VELOCITY

//
