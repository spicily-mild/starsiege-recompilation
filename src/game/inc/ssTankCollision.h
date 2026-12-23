//
// ssTankCollision.h -- constants and engine math for Tank::processCollisionImpacts
// (a Tank vtable slot through a thunk; defined in code/ssTankImpacts.cpp).
// It overrides Vehicle's processCollision, calls it in the middle and returns its
// answer in AL.
//
#ifndef _SS_TANK_COLLISION_H_
#define _SS_TANK_COLLISION_H_
class Tank;
class Vehicle;

#include <sim.h>
#include <ml.h>
#include <simMovement.h>

namespace SSTankCollisionLayout
{
   enum                          // simObjectTypes.h
   {
      SSTKC_TypeTerrain      = 0x0002,
      SSTKC_TypeVehicle      = 0x0200,
      SSTKC_TypeAppPair      = 0x3000         // application type bits 12 and 13
   };

   enum
   {
      SSTKC_MountedAntiGravGeneratorByte = 0x40   // byte [2] of the mounted-type word: type bit "aGravGenerator"
   };

}

// The float pool after the function, in address order.  Macros, not const objects: a const float is
// loaded from the data segment, and the original code compares against its own pooled literal.
#define SSTKC_NormalEpsilon 0.001f   // squared-length threshold for the unit +Z fallback
#define SSTKC_One 1.0f
#define SSTKC_Zero 0.0f
#define SSTKC_ImpactCooldown 2.0f     // seconds since the last impact response
#define SSTKC_PushOutSpeed 5.0f
#define SSTKC_PenetrationGap 0.25f    // a penetration threshold in block B, not a radius scale

// Tank::sampleGroundNormalSmoothed: the close-out call.  Herc inlines the equivalent.
#include <ssTankGroundNormal.h>

// The engine math, all cdecl.  Not wrapped in extern "C": the names already have C++ declarations
// reachable from <sim.h> / <ml.h>, so these are overloads on the raw float pointers this file works in.
void  __cdecl m_Point3F_TMat3F_mul( const float *p, const void *m, float *r );
void  __cdecl m_Point3F_RMat3F_mul( const float *p, const void *m, float *r );
float __cdecl m_asm_dot3( const float *a, const float *b );
void  __cdecl m_Point3F_normalizef( float *p );

#endif   // _SS_TANK_COLLISION_H_
