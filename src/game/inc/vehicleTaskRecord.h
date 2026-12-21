#ifndef _SSLOCOTERRAINCLOSE_H_
#define _SSLOCOTERRAINCLOSE_H_

#include <base.h>
#include <types.h>

//
// vehicleTaskRecord.h -- two leaves on the AI task record at vehicle[0x2f4] (SSAiTaskOwner::copyOwnerTransformAndPoint,
// the first (52 B) and SSAiTaskOwner::clearTaskTargetFields, 29 B; declared in ssLocoTerrain.h).
// Both are __fastcall with the task as the object; the first takes matOut and pointOut; both
// end in a bare `ret`. The first calls the engine's m_Point3F_TMat3F_mul (__cdecl).
//

namespace SSLocoTerrainCloseLayout
{
   enum
   {
      LtcMat3Dwords       = 13,
   };
}

#endif
