#ifndef _SS_SHIPPED_SMOKE_PUFF_H_
#define _SS_SHIPPED_SMOKE_PUFF_H_

// Original SmokePuff layout; allocation/registration awaits native Projectile integration.
#include <simMovement.h>
#include <simEv.h>
#include <fxRenderImage.h>
#include <resManager.h>
#include <ts_shape.h>

class SmokePuff : public SimMovement
{
public:
   SmokePuff( const Point3F &position, const Point3F &velocity );
   virtual ~SmokePuff();
   virtual bool processEvent( const SimEvent *event );
   virtual bool processQuery( SimQuery *query );
   virtual bool onAdd();
   virtual void buildContainerBox( const TMat3F &mat, Box3F *box );

   void update();

   Point3F spawnPosition;                                        // constructor source
   Point3F launchVelocity;                                 // constructor velocity
   Resource<TSShape> shapeResource;                          // descriptor member type
   float birthTime;                                          // initialized by onAdd
   float lastUpdateTime;                                        // initialized by onAdd
   fxRenderImage renderImage;                                     // descriptor typed member
   UInt8 hasRendered;                                       // query/update latch
};


#endif
