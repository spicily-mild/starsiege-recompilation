#ifndef _SSSEQUENCETIMINGS_H_
#define _SSSEQUENCETIMINGS_H_

#include <ts_shapeInst.h>

//
// ssSequenceTimings -- two routines SSHercObject::spawnIntoWorld calls.
//
//    CacheSequenceTimings   called from spawnIntoWorld
//    RetargetNotifyLink     called from spawnIntoWorld
//
// The two are unrelated: one calibrates shape animation on a herc, the other re-points an orbit camera.
#include <types.h>


//=============================================================================================
// cacheSequenceTimings
//=============================================================================================
//
// A one-time animation calibration run once per spawn. It plays sequences to their full duration
// with the shape's root delta transform zeroed (a TMat3F identity in the shape instance, so its
// translation y is not a scale), and caches duration / root displacement along y, i.e. an inverse speed.
// Then it restores the pose it started from.
//
// The sequence table is reached through the herc's shape; TS::Shape::Sequence is 0x20 bytes with fDuration
// as its third dword, so the reads are the durations of sequences 0, 1, 7, 4.
//
//     thread time scale 0  =  duration(seq 0) / rootDeltaY(seq 0)
//     thread time scale 1  =  duration(seq 1) / rootDeltaY(seq 1)
//     thread time scale 7  =  duration(seq 7) / rootDeltaY(seq 7)
//     turn rate K2         =  K2 * duration(seq 4)
//     turn rate K1         =  K1 * duration(seq 4)
//
// K1 and K2 are 4 and 8 divided by a single-precision pi, widened to long double:
//      1.2732395093040454   (not 4/M_PI)
//      2.546479018608091    (not 8/M_PI)
//
// Unconditional stores: a run of animation constants (0.3f, 1.0f, 1.0f, 1.0f, 1.0f), a byte = 0,
// the thread CreateThread returned, a zero, two fields copied from the definition, maxForPosVel from the definition, and
// the three animation state indices = 2, the last-listed one first. spawnIntoWorld stores the three 2's as well, before
// the call; both are kept.
//
// The three animation state indices are set by applyPackedAnimationStatus from the
// 4-bit fields of a 16-bit word in the herc.

// The 28-byte record, read raw by Herc::unpackUpdate and applied by
// applyPackedAnimationStatus: the three nibbles become the indices above, the rest are
// Thread::setStatus's arguments.
struct SSPackedAnimStatus
{
   UInt16 indices;               // (w >> 8) & 0xf, (w >> 4) & 0xf and w & 0xf: the three sequence indices
   UInt8  state;                 // setStatus's state
   float timeScale;          // the animation thread's time scale, copied to the herc (threadTimeScale)
   float  position;              // setStatus's position
   int    sequence;              // setStatus's sequence
   int    transition;
   int    forwardTransition;
   int    backwardTransition;
};

class Herc;

// applyPackedAnimationStatus (called with the herc and its packed record), called from the tail of
// cacheSequenceTimings when the herc's flag word has bit 1 set and its pending-status flag is set: commits the detail level, sets the
// three indices, calls Thread::setStatus on the herc's thread and stores the record's timeScale in the herc's threadTimeScale.
#endif
