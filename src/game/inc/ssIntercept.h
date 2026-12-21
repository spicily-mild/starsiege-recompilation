#ifndef _SSINTERCEPT_H_
#define _SSINTERCEPT_H_

class SimMovement;

#include <sim.h>
#include <ml.h>

//
// ssIntercept -- the weapon lead solver, and SimMovement's stepped move-to-transform.
//
//    SolveInterceptPoint  (its constant pool includes an 80-bit long double)
//    MoveToTransform      (a one-entry float pool follows it)
//
// solveInterceptPoint keeps the spelling ssSensorNet.h declares (Weapon::solveInterceptPoint);
// this header adds no other.
#include <ssSensorNet.h>
class SSScaledInstanceRecord;


// The matrix is a TMat3F passed by value (52 bytes: `ret 0x3c` pops 52 + 4 + 4, and
// a 13-dword copy takes it out of the parameter); one register is unused.
// inc/ssLocoTerrain.h declares it with a pointer, so this header does not include that one: the
// two spellings mangle differently, which shows as a link error rather than a stack smash.
// Borland -pr pushes left to right, so the last stack argument is the matrix, the middle one the second float and
// the first the third. The third float is the length of a march step; the second is the length the march
// restarts with once processCollision has accepted a collision.



// Callees, declared and defined elsewhere. The four `m_` routines and the two CRT ones are __cdecl
// (the caller pops the stack); under the project's -pr flags __fastcall is the default, so the rest
// are __fastcall.

// -- maths -------------------------------------------------------------------------------------
//    m_Point3F_TMat3F_mul is the engine's own declaration, inc/m_mul.h, __cdecl, (point, matrix, out).
void  __cdecl m_Point3F_TMat3F_mul( const Point3F *a, const TMat3F *b, Point3F *r );

//    Matches inc/ssLocoTerrain.h's spelling so the two mangle identically.

//    The dot product is __cdecl (ssSSDot3 in inc/ssSubsysSensor.h; the five call sites restore the stack
//    with a stack cleanup of 8); inc/ssLocoState.h and inc/ssLocoTerrain.h declare it without __cdecl.

// -- SimMovement's own non-virtual helpers ------------------------------------------------------
//    SimMovement::testImage( SimCollisionImage*, MovementInfo* ); it returns collisionList.EMPTY(),
//    so true means no collision.

// -- the three containers MovementInfo owns, ctor and dtor, all __fastcall: inc/ssLocoTerrain.h --

// -- the game layer ---------------------------------------------------------------------------
                                                                       //   transcribed. It sits
                                                                       //   immediately after this
                                                                       //   function's pool.
                                                                       //   effect and
                                                                       //   its result discarded.

#endif
