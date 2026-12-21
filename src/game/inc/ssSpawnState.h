#ifndef _SSSPAWNSTATE_H_
#define _SSSPAWNSTATE_H_

//
// ssSpawnState.h -- the spawn-time vehicle state, defined in ssSpawnState.cpp:
//
//    ReplicateSpawnState   937 bytes
//    InitHercCollisionAndPhysics                505
//    setVectorAndUpdateFlags (one per mode record, 200 each)
//    InitCameraModeFlags                        117
//    ComputeHeadingFromVector                   108
//
#include <types.h>
#include <ssControlAxis.h>
class TimedTransition;
class Herc;

class RMat3F;

// despite its name the argument is a matrix, not a vector: it reads the second, third
// and fourth dwords, which are m[0][0], m[0][1] and m[0][2] of an RMat3F (`Int32 flags; float m[3][3]`).
// replicateSpawnState passes the herc's transform member, whose `p` lands in the herc.
// One body for the address: ssAiGeometry.cpp (returns float; the x87 result is the same).
float  computeHeadingFromVector( const RMat3F *transform );

// The TimedTransition (inc/ssControlAxis.h) is what the three
// setVectorAndUpdateFlags routines write, one mode record each (modes[0], modes[1],
// modes[2]; the vector is the record's second dword group). Each writes three floats and
// derives one flag bit per component from a compare against 0.0f.
namespace SSAxisLayout
{
   enum
   {
      // The four bits each of the three routines rewrites.
      BitArg      = 0x00010000,         // == SS_AXIS_MODE_BIT16, set from the bool argument
      BitX        = 0x00020000,         // set when component 0 != 0.0f
      BitY        = 0x00040000,         // == SS_AXIS_MODE_BIT18, set when component 1 != 0.0f
      BitZ        = 0x00080000          // set when component 2 != 0.0f
   };
}

// TimedTransition::initModeFlags. __fastcall: stack args are pushed left to right, so
// pushedFirst is the second stack slot -> sampleScale and pushedSecond is the first -> velocityLimit
// (callers push 1.0f then 2.3f). Writes the two floats and rewrites only BitArg in all
// three flag words.

// Returns the mask the original routine hands to setMaskBits, or 0 when the
// 0.0167s rate gate refused, in which case nothing is written. The original routine ORs 0x8000 in on
// every pass that gets through, so 0 is unambiguous. setMaskBits is the caller's: Herc::
// replicateSpawnStateAndMark (herc.h) is the tail that makes the call.

// initHercCollisionAndPhysics is ssHercInitCollisionAndPhysics, defined in ssHercObject.cpp.

#endif
