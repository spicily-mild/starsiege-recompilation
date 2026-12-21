#ifndef _SSTANKLOCO_H_
#define _SSTANKLOCO_H_
class Tank;
class Vehicle;

//
// ssTankLoco.h -- the Tank ground-locomotion cluster (and its callees)
// and the externals it calls.  All eight are __fastcall.
// The Tank's object layout is shifted against the Herc's in the 0xb00-0xd00 band, so none of
// the Herc's offsets apply here.
//
// A float test whose skip is also taken on a NaN is written as the negation of the strict
// opposite, `if( !( a > b ) )`.
#include <sim.h>
#include <ml.h>


// one byte: a bare `ret`, called where the Herc's tick calls testImage.

// -- already spelled elsewhere; same name, same signature ---------------------------------------
float  computeHeadingFromVector( const RMat3F *transform );

#include <ssTankGroundNormal.h>

// ( prev, cur, target, rate ), pushed left to right, `rate` the last stack slot.
bool  classifySignedInputRange( float prev, float cur,
                                    float target, float rate );

// Original globals, defined elsewhere.
extern UInt8 ssMissionStartFlag;
extern UInt8 gSSEditEventStateCopy;

#endif // _SSTANKLOCO_H_
