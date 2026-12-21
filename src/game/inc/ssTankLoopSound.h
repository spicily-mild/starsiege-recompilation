#ifndef _SSTANKLOOPSOUND_H_
#define _SSTANKLOOPSOUND_H_
class Tank;
class Vehicle;

//
// ssTankLoopSound.h -- Tank::updateLoopingSoundPosition (declared in ssTankLoco.h and
// tank.h), with startLoopingSound and stopLoopingSound, which tank.cpp
// owns as typed members.  Three register arguments: the vehicle, a TMat3F pointer (the
// matrix, not the transform), the velocity, forwarded untouched to
// Sfx::Manager::setTransform( const TMat3F &, const Point3F & ).
//
// Three fields form the state machine: soundRunning, soundStopped ("stopped on
// purpose") and soundHandle (zero when none).  stopLoopingSound sets soundStopped to 1 as its
// first instruction, before it checks that anything is playing; startLoopingSound clears it first.
// The update does:
//     if( !running && !stopped )  startLoopingSound
//     if( !running ) return;  if( !handle ) return;
//     sfx = manager->vtbl[0x68]( manager, 0x15 );  if( !sfx ) return;
//     if( !selectHandle( sfx, handle ) )  { stopLoopingSound; return; }
//     setTransform( sfx, xform, velocity )
// The running flag is read twice on purpose (startLoopingSound may set it between the reads), and
// setTransform receives the Sfx subsystem, not the handle: selectHandle makes the handle current
// as a side effect and its result is only a liveness test.
//

#include <sim.h>
#include <ml.h>

namespace SSTankLoopSoundLayout
{
   enum Offsets
   {
      SoundIdNone      = -1,

      SfxSubsystemId   = 0x15,

      StartSetsRunning = 1,
      StartSetsStopped = 0        // the first instruction of startLoopingSound
   };
}

// Sfx::Manager::playAt( DWORD, const TMat3F &, const Vector3F & ), an adapter that forwards to soundFX.h's
// overload; two more adapters are
// Sfx::Manager::stop() and release() (ssSubsysSensor.h:398-399).
// selectHandle's parameter is a pointer in the original mangling (`pv`) where ssSubsysSensor.h
// declares Int32; left alone because five files use that name.

#endif
