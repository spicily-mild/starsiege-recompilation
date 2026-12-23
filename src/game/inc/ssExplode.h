#ifndef _SSEXPLODE_H_
#define _SSEXPLODE_H_
class Vehicle;

//===============================================================================================
// ssExplode.h -- Vehicle::explode (the name is from its error string).
//
// By the time it runs the decision to explode has crossed the wire. It breaks the vehicle's shape
// into TS::PartInstance parts, wraps each in a SimPartDebris, throws them, and hands the lot to a
// SimPartDebrisCloud. The 48 bytes after its `ret` are its twelve float
// literals, listed at the constants below.
//
// Inlined engine code: TMat3F::inverse() (m_mat3.h; on a singular matrix the original code skips the
// write-back, so only the position is negated and rotated), TMat3F::identity() (the stores come out
// m[2][1] m[1][2] m[2][0] m[1][0] m[0][2] m[0][1], the order of the chained assignment), SimDebris::
// setExplosion( int, float ) (simdebris.h) and SimDebris::setLighting( float ).
//
// Callees (Borland __fastcall pushes stack arguments left to right):
//     TS::PartInstance::breakShape( ShapeInstance*, NodeInstance* startNode,
//                      NodeInstance* breakNode, Vector<PartInstance*>& partList, bool separateObjects, ResourceManager& )
//     TS::PartInstance::breakShape( ShapeInstance*, NodeInstance* startNode,
//                      float probBreak, Vector<PartInstance*>& partList, ResourceManager& )
//     SimPartDebris::SimPartDebris( TSPartInstance*, SimDebrisPartInfo*, float timeOut )
//     SimPartDebrisCloud::SimPartDebrisCloud( SimPartDebris** list, int listSize )
//     Sfx::Manager::playAt( DWORD id, const TMat3F& tmat, const Vector3F& vel )
//     SimDebris::setDuration( float )
//     SimDebris::setBounceSound( int, float velThresh, float timeThresh )
//     SimMovement::setAngulerVelocity( const Vector3F& )
//===============================================================================================

#include <sim.h>
#include <m_mat3.h>
#include <m_point.h>
#include <m_random.h>
#include <tVector.h>
#include <SimPartDebris.h>
#include <ts_partInstance.h>
#include <ts_shapeInst.h>
#include <simdebris.h>
#include <soundFX.h>

class ResourceManager;

// Constants, read out of the original image. The float pool: 9.99999996e-13, 1.0, 0.0,
// 1200.0, 600.0, 0.75, 0.6, 0.8, 2^-32 (Random::getFloat's scale), 0.5, 3*pi, 3*pi/2.

// IsZero(det) with EQUAL_F = 1e-6: float(1e-6)^2.

// The parameters selected by the primary/secondary region test; the original code
// emits four separate ternaries, not one if/else block.
#define SS_EXPLODE_EXPLOSION_PRIMARY   0x00055c1eL   // 351262
#define SS_EXPLODE_EXPLOSION_SECONDARY 0x00055c6dL   // 351341 -- original as 0x55c1e + 0x4f
#define SS_EXPLODE_IMPULSE_PRIMARY     1200.0f
#define SS_EXPLODE_IMPULSE_SECONDARY   600.0f
#define SS_EXPLODE_EXPIRE_P_PRIMARY    1.0f
#define SS_EXPLODE_EXPIRE_P_SECONDARY  0.75f

// chooser[0].p is overwritten on every call, before any debris is made:
//     table[0].p = 0.8f - 0.6f * shapeDetailScale
// with shapeDetailScale read from a global that holds 1.0f.
#define SS_EXPLODE_DETAIL_P_BASE       0.8f
#define SS_EXPLODE_DETAIL_P_SCALE      0.6f

// SimPartDebris timeOut, pushed as the fourth constructor argument.
#define SS_EXPLODE_DEBRIS_TIMEOUT      1000.0f       // 0x447a0000

// TS::PartInstance::breakShape's probBreak in the probability arm.
#define SS_EXPLODE_BREAK_PROBABILITY   0.85f         // 0x3f59999a

// SimDebris::setBounceSound.
#define SS_EXPLODE_BOUNCE_SOUND        0x000706e3L   // 460003
#define SS_EXPLODE_BOUNCE_VEL_THRESH   8.0f
#define SS_EXPLODE_BOUNCE_REFRACTORY   0.25f

// SimMovement::setAngulerVelocity's range: getFloat() * 3*pi - 3*pi/2.
#define SS_EXPLODE_SPIN_RANGE          ( 3.0f * (float) M_PI )
#define SS_EXPLODE_SPIN_HALF_RANGE     ( 1.5f * (float) M_PI )

// The Vector<TS::PartInstance*> is constructed with a block size of 5 (a 16-bit
// load: Vector(short bsize), tVector.h).

// The two vehicle flags tested off the type word.
#define SS_EXPLODE_FLAG_SPIN_DEBRIS    0x00200000L
#define SS_EXPLODE_FLAG_RANDOM_IMPULSE 0x02000000L

// The string, verbatim.
#define SS_EXPLODE_RANGE_ERROR "Vehicle::explode: componentId out of range."

// The two original SimDebrisPartInfo tables, from .data. The stride is 24 bytes with a pointer in the
// sixth slot, every record pointing shapeDetailScale at a 1.0f global. Both end in a
// catch-all record with radius 0x501502f9 (about 1.0e10). The first record's p is dead data
// (overwritten).

// 4 records.  Used for a secondary region.
extern SimDebrisPartInfo ssExplodeChooserSecondary[ 4 ];

// 6 records.  Used for the primary region.
extern SimDebrisPartInfo ssExplodeChooserPrimary[ 6 ];

// The debris id is SimDebris::debrisID; 0x0005dfeb is the id of the secondary table's catch-all,
// compared.
#define SS_EXPLODE_SECONDARY_CATCHALL_ID  0x0005dfebL


#endif
