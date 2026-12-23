#ifndef _SSLOCOTERRAIN_H_
#define _SSLOCOTERRAIN_H_

class SSAiTaskOwner;
struct SimDamageEvent;
class Vehicle;

#include <sim.h>
#include <ml.h>

//
// ssLocoTerrain.h -- terrain placement, the per-tick movement advance and the ground-contact test:
//
//    ComputeDropPlacementTimed  1167 B  (ssMlComputeDropPlacementTimed)
//    TestImage                  1140 B  (ssMlTestImage)
//    AlignToTerrainHeading       863 B  (ssMlAlignToTerrainHeading)
//
// The three are declared in ssMissionLoco.h, which ssMissionLoco.cpp already calls; the definitions
// are in ssLocoTerrain.cpp. The callees below are declared and defined elsewhere.
//

#include <ssMissionLoco.h>

// alignToTerrainHeading's float pool.
#define SS_LT_GROUND_LIFT       0.5f
#define SS_LT_OVERLAP_SLACK     0.1f
#define SS_LT_PLACE_LIFT        0.1f
#define SS_LT_PUSH_STEP         10.0f
#define SS_LT_PUSH_ITERATIONS   20

// The math library, all cdecl.
// m_Point3F_lenf: the fast approximation, not the exact length.

// SimMovement, the engine side. The setter is SimMovement::setPosition (inc/simMovement.h).

// not a testImage. The matrix is passed BY value (52 bytes: the callee pops 0x3c, takes
// the address of the parameter and copies 13 dwords out of it); inc/ssIntercept.h declares the same.
// computeDropPlacementTimed pushes 0.1f then 5.0f after the matrix.


// The game layer.
                                                                 //   x87 stack and writes 2.0f to vehicle[0x180]
                                                                 //   remodelled signature of esDropPointGroup.h's
                                                                 //   ssChooseDropPointTransform


#endif // _SSLOCOTERRAIN_H_
