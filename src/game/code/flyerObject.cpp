#include <grdFile.h>              // the pool opens .dtb .dtf .sae
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simGame.h>
#include <vehicleRenderImage.h>
#include <flyer.h>
#define FL_QUANTISE_ANGLE16( dst, radians ) \
   { \
      float t = (float) ( ( (radians) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) ); \
      (dst) = (Int32) ( ( t > 1.0f ? t - (Int32) t \
                                   : t < -1.0f ? t - ( (Int32) t - 1 ) \
                                               : t ) * 65534.0f + 0.5f ); \
   }
#define FL_NAV_JITTER( axis, noiseMember )                                                                     \
   {                                                                                                           \
      float noise = ( noiseMember );                                                                           \
      float span = noise - 0.0f;                                                                               \
      ( axis ) = (float) ( (long double) ( axis )                                                              \
                           - ( ( (long double) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F * span + 0.0f ) \
                               + 0.5f * ( noiseMember ) ) );                                                   \
   }
class Vehicle;
#include <simCameraOrbit.h>
#include <SimPartDebris.h>
#include <ssRandomScale.h>
extern const Int32 flPodCodes[ 4 ];
extern const Int32 flCtlCodes[ 4 ];




// Row 1 of the object transform, copied through a 12-byte stack temporary into *out, which is returned.
//@WRITTEN 0x0043a6bc Flyer::getForwardVector
Point3F *Flyer::getForwardVector( Point3F *out )
{
   const RMat3F *m = &publishedTransform;
   Point3F row;
   row.x = m->m[ 1 ][ 0 ];
   row.y = m->m[ 1 ][ 1 ];
   row.z = m->m[ 1 ][ 2 ];
   out->x = row.x;
   out->y = row.y;
   out->z = row.z;
   return out;
}


// The aimed mount's world transform: out = objectTransform * mountTransform * makeMatrix( aimAngles ).
// The mount transform is the shape instance's node transform; the aim matrix is built from the
// cached aim angles and the point, the position stored before makeMatrix runs (the TMat3F
// constructor's order, as Flyer::inspectRead has it).  Then the manager test picks the object
// transform: on the server side the server copy, on a client the live transform.  The multiply is
// the cdecl TMat3F multiply, whose last pushed value is the first operand.
//@WRITTEN 0x0043a6f4 Flyer::computeAimedMountWorldTransform
void Flyer::computeAimedMountWorldTransform( TMat3F *out )
{
   TMat3F mount;
   mount = esShapeInstance->getTransform( aimNodeIndex );
   TMat3F aim( (const EulerF &) weaponAimAngles, cockpitPoint );

   TMat3F mounted;
   m_mul( aim, mount, &mounted );

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      m_mul( mounted, rxTransform, out );
   else
      m_mul( mounted, publishedTransform, out );
}

//=================================================================================================
// -- computeAimSolutionWithoutDisturbingAim.  The aim-limit vector aimLimits is
// saved, zeroed unless the aim is both enabled (trackedTarget non-zero) and flagged (aimSolutionEnabled),
// the vehicle-level aim solver runs, and the vector is put
// back -- whatever the solver wrote to it is discarded.
//=================================================================================================
//@WRITTEN 0x0043a7c4 Flyer::computeAimSolutionWithoutDisturbingAim
void Flyer::computeAimSolutionWithoutDisturbingAim()
{
   Point3F saved = aimLimits;

   if( !( trackedTarget != 0 && aimSolutionEnabled != 0 ) )
      aimLimits.set( 0.0f, 0.0f, 0.0f );

   computeAimSolutionInLocalSpace();

   aimLimits = saved;
}

//---------------------------------------------------------------------------------------------
// -- activateOrbitCamera, Herc::updateEyeTransform's twin.  The base transform is the
// destroyed flyer's explosion carrier (its broken-node transform, with the carrier's own transform advanced by its velocity
// over the time since its last update); with no carrier the orbit camera takes the flyer as its target and the console is
// told to focus it, and nothing else happens.  A live flyer uses the aimed node's transform.  The look rotation (the aim
// angles as an EulerF, the cockpit point as its translation) is composed with the base, then with the published transform, into
// the eye transform, and normalised.
//@WRITTEN 0x0043a834 Flyer::activateOrbitCamera
void Flyer::activateOrbitCamera()
{
   TMat3F baseTransform;
   TMat3F lookRotation;
   TMat3F composed;
   if( destructionState == 1 )
   {
      if( explosionCarrierDebris )
      {
         baseTransform = brokenNodeToWorld;
         publishedTransform = explosionCarrierDebris->getTransform();
         Point3F velocity = explosionCarrierDebris->getLinearVelocity();
         float dt = manager->getCurrentTime() - explosionCarrierDebris->getLastUpdateTime();
         velocity.x *= dt; velocity.y *= dt; velocity.z *= dt;
         publishedTransform.p += velocity;
      }
      else
      {
         SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
         if( orbit )
         {
            orbit->setTarget( this );
            orbit->startAxisTransitions();
         }
         Console->evaluate( "focusCamera(\"orbitCamera\");", true );
         return;
      }
   }
   else
      baseTransform = esShapeInstance->getTransform( aimNodeIndex );

   EulerF *look = (EulerF *) &aimAngles;
   const Point3F &cockpit = cockpitPoint;
   lookRotation.p = cockpit;
   look->makeMatrix( &lookRotation );
   lookRotation.flags |= TMat3F::Matrix_HasTranslation;
   m_mul( lookRotation, baseTransform, &composed );
   m_mul( composed, publishedTransform, &eyeTransform );
   eyeTransform.normalize();
}

//@ 0x0043abe0
void Vehicle::flagViewpointNear( const void *ref )
{
   const float *p = &( (const TSRenderContext *) ref )->getCamera()->getTCW().p.x;
   const float *q = &eyeTransform.p.x;

   //------------------------------------------------------------------------------------------
   // Each difference is computed twice, not squared from one value:
   //
   //     a load and subtract, repeated, then a multiply     (and twice more)
   //     faddp after each of the second and third terms -> ((dx2 + dy2) + dz2)
   //
   // Written twice here for a reason, not for fidelity theatre: under -ff the x87 holds each
   // difference at 80-bit extended precision, and hoisting it into a `float dx` would round it to
   // 32 bits before the multiply and change the product.
   //------------------------------------------------------------------------------------------
   // falls through to the `= 1` arm.  The whole sum stays on the x87 stack (no float temporary).
   if( ( p[ 0 ] - q[ 0 ] ) * ( p[ 0 ] - q[ 0 ] ) +
       ( p[ 1 ] - q[ 1 ] ) * ( p[ 1 ] - q[ 1 ] ) +
       ( p[ 2 ] - q[ 2 ] ) * ( p[ 2 ] - q[ 2 ] ) < 1.0f )
      clientRenderImage->animationDetailEnabled = 1;
   else
      clientRenderImage->animationDetailEnabled = 0;
}

