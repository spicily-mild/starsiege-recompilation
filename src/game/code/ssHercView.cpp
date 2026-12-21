#include <grdFile.h>        // its default-argument literals (.dtb .dtf .sae) open the string pool
#include <simAction.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <herc.h>
#include <simCameraOrbit.h>
#include <SimPartDebris.h>
#include <vehicleRenderImage.h>
//@WRITTEN 0x004a4530 Herc::computeAimedMountWorldTransform
void Herc::computeAimedMountWorldTransform(TMat3F *out)
{
   if (cockpitDetailIndex != NoCockpit)
      esShapeInstance->animateDetail(cockpitDetailIndex);

   TMat3F node;
   if (cockpitNodeIndex != NoCockpit)
      node = esShapeInstance->getTransform(cockpitNodeIndex);
   else
      node = esShapeInstance->getTransform(aimNodeIndex);

   TMat3F aim( (const EulerF &) weaponAimAngles, cockpitPoint );

   TMat3F mounted;
   m_mul( aim, node, &mounted );
   m_mul( mounted, publishedTransform, out );
}

// TMat3F::set( EulerF, Point3F ) is the engine's inline for the p copy, makeMatrix and the translation flag (the cast
// on aimAngles stays: the member is a Point3F, EulerF has a constructor).
//@WRITTEN 0x004a461c Herc::updateEyeTransform
void Herc::updateEyeTransform()
{
   TMat3F baseTransform;
   TMat3F lookRotation;
   TMat3F composed;
   if (destructionState == 1) {
      if (explosionCarrierDebris) {
         baseTransform = brokenNodeToWorld;
         publishedTransform = explosionCarrierDebris->getTransform();
         Point3F velocity = explosionCarrierDebris->getLinearVelocity();
         float dt = manager->getCurrentTime() - explosionCarrierDebris->getLastUpdateTime();
         velocity.x *= dt; velocity.y *= dt; velocity.z *= dt;
         publishedTransform.p += velocity;
      } else {
         SimCameraOrbit *orbit = (SimCameraOrbit *)manager->findObject("orbitCamera");
         if (!orbit) return;
         orbit->setTarget(this);
         Console->evaluate("focusCamera(\"orbitCamera\");", true);
         orbit->startAxisTransitions();
         return;
      }
   } else if (cockpitNodeIndex != NoCockpit && cockpitDetailIndex != NoCockpit) {
      esShapeInstance->animateDetail(cockpitDetailIndex);
      baseTransform = esShapeInstance->getTransform(cockpitNodeIndex);
      baseTransform.p.y = 0.0f;
   } else {
      baseTransform = esShapeInstance->getTransform(aimNodeIndex);
   }
   lookRotation.set( *(EulerF *)&aimAngles, cockpitPoint );
   m_mul(lookRotation, baseTransform, &composed);
   m_mul(composed, publishedTransform, &eyeTransform);
   eyeTransform.normalize();
}

//@WRITTEN 0x004a4a24 Herc::updateViewpointNear
void Herc::updateViewpointNear(TSRenderContext *context)
{
   const Point3F &cameraPoint = context->getCamera()->getTCW().p;
   const Point3F &eyePoint = eyeTransform.p;
   if ((cameraPoint.x - eyePoint.x) * (cameraPoint.x - eyePoint.x) +
       (cameraPoint.y - eyePoint.y) * (cameraPoint.y - eyePoint.y) +
       (cameraPoint.z - eyePoint.z) * (cameraPoint.z - eyePoint.z) < 1.0f)
      clientRenderImage->animationDetailEnabled = 1;
   else clientRenderImage->animationDetailEnabled = 0;
}

//@WRITTEN 0x004a4a90 Herc::initializeCockpitNodes
void Herc::initializeCockpitNodes()
{
   Vehicle::initializeCockpitNodes();

   cockpitNodeIndex = shapeHandle->findNode( "cam" );
   if ( cockpitNodeIndex < 0 )
      cockpitNodeIndex = shapeHandle->findNode( "camera" );

   cockpitDetailIndex = shapeHandle->findDetail( "cam" );
   if ( cockpitDetailIndex < 0 )
      cockpitDetailIndex = shapeHandle->findDetail( "camera" );
}
