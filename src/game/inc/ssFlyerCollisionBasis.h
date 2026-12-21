#ifndef SS_FLYER_COLLISION_BASIS_H
#define SS_FLYER_COLLISION_BASIS_H

#include "ml.h"

class SSFlyerCollisionBasis {
public:
   Point3F direction;
   float signedProjection;
   float absoluteProjection;
   float extent;
   Int32 axisIndex;
   bool flyerBuildCollisionBasis( Point3F *normal,
                                RMat3F *matrix, float force, float projection );
};

void flyerSortCollisionBasis(SSFlyerCollisionBasis **first,
                               SSFlyerCollisionBasis **second,
                               SSFlyerCollisionBasis **third);

#endif
