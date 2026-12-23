#ifndef _SSCONTROLAXIS_H_
#define _SSCONTROLAXIS_H_
#include <timer.h>
#include <bitset.h>
class Vehicle;

//
// ssControlAxis.h -- TimedTransition: one control axis and its timed-transition state machine
// (initTimedTransition; no RTTI). A vehicle holds four of them, in consecutive members,
// and handleVehicleControlAxisEvent routes each axis event
// to one. Embedded axes sit 0x78 apart. The bodies are in ssOnAddInit.cpp.
//
// `mode` points at one of the three embedded records; the leading
// flags dword of the selected record decides which terminal state a zero input lands in. `state`
// takes the SS_AXIS_STATE_* values. The vector of each record and the meaning of its flag
// bits are not known.
//

// One of the three embedded mode records: a flags dword plus three floats.
//
// The flags are a BitSet32: the constructor stores +0 twice (BitSet32's own constructor, then the
// body's `flags = 0`), and the assignment goes through BitSet32's conversion and operator=. Those
// inline temporaries leave SimCameraOrbit's constructor without a register for
// &distanceAxis; with a plain Int32 that constructor was 40 bytes too long.
class SSControlAxisMode
{
public:
   BitSet32 flags;      // of the record
   float    v[3];

   SSControlAxisMode()
   {
      flags = 0;
      v[0] = 0.0f; v[1] = 0.0f; v[2] = 0.0f;
   }

   // User-declared, as the original copies show it: the vector first, the flags word last
   // (SimCameraOrbit's and SimCameraEasy's constructors).
   SSControlAxisMode &operator=( const SSControlAxisMode &m )
   {
      v[0] = m.v[0];
      v[1] = m.v[1];
      v[2] = m.v[2];
      flags = m.flags;
      return *this;
   }
};


// The two flag bits that are read, named by value (their meaning is not known). With the input
// near zero:
//   modes[0].flags & 0x10000   set   -> state 4 (if 0x40000 also set) or state 1
//                              clear -> state 8 (if 0x40000 set and state != 1) or state 1
//   modes[1].flags & 0x10000   set   -> state 4, else state 1
// 0x40000 is the one bit tested two ways in resetAxisToRestPosition (as a word and as a byte).
// The three setters use 0x10000 for the bool argument and 0x20000 /
// 0x40000 / 0x80000 for the vector's x / y / z, at record bases 0x08, 0x18, 0x28.
enum
{
   SS_AXIS_MODE_BIT16 = 0x00010000,
   SS_AXIS_MODE_BIT18 = 0x00040000
};

enum
{
   SS_AXIS_STATE_IDLE      = 1,   // nothing to advance: advanceAxisServo returns at once
   SS_AXIS_STATE_SEEKING   = 2,   // accelerating towards `target` (the sample), by the mode's first two vector terms
   SS_AXIS_STATE_RETURNING = 4,   // the input went to zero: running back to rest (target 0), `current` zeroed on arrival
   SS_AXIS_STATE_BRAKING   = 8    // the input went to zero with the axis moving: decelerating the velocity to a stop
};

class TimedTransition
{
public:
   Int32              state;         // one of the SS_AXIS_STATE_* values
   SSControlAxisMode *mode;          // points AT one of modes[0..2] below
   SSControlAxisMode  modes0, modes1, modes2;    // three members, not an array (an array would be built by a vector-new loop)
   float              target;        // where the axis is heading
   float              velocityLimit; // the bound on |velocity|; advanceAxisServo clamps to [-limit, limit]; set by initModeFlags (1.0f / 2.3f)
   float              velocity;      // the axis velocity: advanceAxisServo reads, integrates and clamps it
   float              current;       // the axis's present value
   float              sampleScale;   // a float; ssTickComputeAimSolutionInLocalSpace multiplies the axis sample by it
   Timer              holdTimer;     // a Core Timer (24 bytes); resetTimedTransition calls
                                     //        Timer::reset on it.  Raw here so this header does not
                                     //        drag <windows.h> into every includer; the .cpp casts.
   Int32              holdCount;     // outstanding non-zero inputs; see ssResetAxisToRest
   UInt8              latched;       // a snapshot of `current` is held in latchValue
   float              latchWidth;    // dead zone measured FROM latchValue, not from zero
   float              latchValue;    // the snapshot the dead zone is measured from
   UInt8              unreadTailByte;      // cleared by the constructor, never read; the object is 0x78

   TimedTransition();

   void  resetTimedTransition();
   // `delta` is not necessarily a time.
   void  advanceTimedTransition( float delta );
   // The entry point: routes to resetAxisToRestPosition, advanceTimedTransition or
   // applyAxisDeadZone by the mode bits.
   void  applyClampedAxisValue( Int32 inputMode, float value );
   // `countHold` is the original's register argument, `value` the stack float.
   void  resetAxisToRestPosition( bool countHold, float value );
   void  applyAxisDeadZone( float value );
   // One servo step: takes the hold timer's elapsed time and moves `current` toward `target`.
   void  advanceAxisServo();
   // Write mode record 0 / 1.
   void  setMode0Vector( bool flag, float x, float y, float z );
   void  setMode1Vector( bool flag, float x, float y, float z );
   // Record 2.
   void  setMode2Vector( bool flag, float x, float y, float z );
   // Stores the two pushed floats and rewrites only the argument bit of all three records.
   void  initModeFlags( bool flag, float pushedFirst, float pushedSecond );


   SSControlAxisMode &modes( Int32 i ) { return ( &modes0 )[ i ]; }
   // No null test: callers test the axis pointer themselves.
   void start( float targetValue, float width );
   void retarget( float targetValue, float width );
};

// The mode bits the event carries, tested by applyClampedAxisValue as a byte.
enum
{
   SS_AXIS_INPUT_TO_REST    = 0x02,   // route to resetAxisToRestPosition
   SS_AXIS_INPUT_TO_TIMED   = 0x04,   // route to TimedTransition::advanceTimedTransition, value NOT clamped
   SS_AXIS_INPUT_NO_TALLY   = 0x08    // when SET, the hold counter is NOT touched.  Inverted at the
                                      // call: the argument is 1 when the bit is clear
};

// The rate advanceTimedTransition multiplies its argument by; initialised to 0.002f
// and read nowhere else.
extern float gSSTimedTransitionRate;


//=============================================================================================
// handleVehicleControlAxisEvent, the caller of everything above (ssOnAddInit.cpp).
//
// The event is a SimActionEvent (type 0x40b): action is the id the switch switches on;
// device is handed to applyClampedAxisValue as `mode`; fValue is the sample.
// What device holds is not known: two arms test it == 1, the rest use it as a bit mask.

// The action ids the switch dispatches on (IDACTION_*, 500000..500999, from action.strings.cs).
// Ids 500002..500009 (weapon select, group, mode, reactor) and 500013 MOVE_X go to handleInGameCommand.
// IDACTION_PITCH and IDACTION_ROLL are the Flyer's two extra axes (Flyer::handleVehicleControlAxisEvent);
// IDACTION_CENTER_TURRET and IDACTION_CENTER_BODY are Tank::handleAxisInputEvent only.
enum
{

   // A bare 999, tested only in the opening guard when the mode word is 2. Not an action id (that
   // band starts at 500000) and in no original script; all three sibling dispatchers swallow it.
   SS_ACT_999                   = 0x3e7
};

// The four axis objects: YAW, MOVE_Y / speed (the throttle),
// LOOK_X (view yaw), LOOK_Y (view pitch).

class SimActionEvent;

// the console preference "$pref::backturnReversed"; its only
// consumer is the IDACTION_YAW arm, which inverts the yaw sample while the throttle axis's `current`
// is negative. A plain variable here: the original code registers it with the console at startup
// and whoever wires the input path up should. Initial value 0.
extern UInt8 ssPrefBackturnReversed;

// `vehicle` is a byte base (the ssSpawnState.cpp convention: SSHercObject is
// offset-mapped and must not grow). `simActionEvent`: only its action, device and fValue are read.

#endif
