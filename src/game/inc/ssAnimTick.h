#ifndef _SSANIMTICK_H_
#define _SSANIMTICK_H_
class Vehicle;

//
// ssAnimTick -- three per-frame routines that share nothing but a clock.
//
//    Weapon one-shot animation advance   172 bytes
//    Six-axis control sample             139 bytes
//    Viewpoint-proximity flag            102 bytes (one body, three emissions)
//
// Weapon one-shot advance. The weapon's mount record item is the mounted
// Weapon (weaponArray.h). Fields it reads:
//
//     The manager; its time member is the clock, in seconds
//     The ShapeInstance                   the TS Thread
//     BYTE, "a one-shot is playing"       float, the clock reading last seen
//     float, when the one-shot ends       BYTE, "the visibility window is open"
//     BYTE, "this weapon is in set 0xe"   float, when that window closes
//
// The window test is reached from both the playing arm and the idle one, so it is not
// nested in `playing`. The float compares are the ordered `now >= endTime` and `now >= windowEnd`
// (a NaN fails them and the skip is taken); do not flip them.
//
// Six-axis sample. Six blocks, in a row, each go through the servo update
// and then read a result field; the results are two Point3F. The
// servo update is not transcribed. sampleScale is a per-axis scale.
//
// Viewpoint flag. Writes `( d2 >= 1.0f ) ? 0 : 1` to a byte of the object the vehicle holds as its viewpoint,
// where d2 is the squared distance between ref's Point3F (through ref's pointer)
// and the Point3F. Each difference is computed twice (x87 extended precision under
// -ff), so it is written twice; a NaN falls through to the `= 1` arm. The call sites pass
// renderArg's member as ref, which stays `void *`.
//

#include <types.h>


// __fastcall( the object arrives in a register ). Returns nothing.
// is ssAxisSample (ssControlAxisQueries.h), a header static with no out-of-line copy.


// one body, three original addresses.
// __fastcall( the vehicle and ref arrive in registers ). Returns nothing.

#endif //_SSANIMTICK_H_
