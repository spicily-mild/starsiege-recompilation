//
// ssTankPhysics.cpp -- the Tank module that starts (axis-first header statics): forward vector, aimed mount, two-timer rates, eye transform, cockpit nodes, collision, impact, recoil, spawn physics, damage regions, addForce.  Was ssLocoTick.cpp and parts of tank.cpp, ssTank{Eye,Collision,Impact,Recoil,Query}.cpp.  What follows is the header of its former content: the TWO callers of the Tank locomotion cluster, transcribed from Starsiege.exe.
//
//    376 B, 113 instructions, ret
//    733 B, 217 instructions, ret
//
// These are those two callers. Nothing here re-transcribes anything: every callee that already has
// a spelling in the tree is called under that spelling.
//
// The order of each body is the original order, top to bottom, including the order of independent
// stores, and every block carries the address it starts at so the two can be read side by side.
//
//
// is written whole elsewhere (ssVehicleTick), so nearly every field and
// every call in the larger of these two
// functions can be checked against it.  Where the two
// Agree that is recorded; where they disagree the disagreement is written out rather than smoothed
// over, because a 30% instruction difference between twins is exactly where a copied transcription
// silently reads a Tank at Herc offsets.  Section markers below flag all six differences.
//

#include <grdFile.h>                 // the pool opens .dtb .dtf .sae
#include <ssAngles.h>
#include <ssControlAxisQueries.h> // the module's header statics, axis first
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

#include <ssTankCollision.h>
#include <ssTankImpact.h>
#include <ssTankRecoil.h>
#include <simCameraOrbit.h>
#include <simdebris.h>
#include <vehicleRenderImage.h>
#include <ssVehicleDefClasses.h>
#include <simGame.h>
class Vehicle;
class Tank;

using namespace SSTankCollisionLayout;
using namespace SSTankImpactLayout;
using namespace SSTankRecoilLayout;

// fabs is lowered as a compare against 0.0 that takes the negate arm when the comparison is unordered.
// It is a macro for the two operands that are plain members or locals: the compiler re-reads the
// operand at each arm.
#define SS_LS_FABS( v ) ( ( v ) > 0.0f ? ( v ) : -( v ) )

// TI4-TI7 (see inc/ssTankImpact.h section 7), on the real members.
// TI4: the clamped velocity component is the third float of the Point3F step 1 zeroes.
// TI5: the cleared Point3F ends exactly where the ground normal begins.
// TI6: the vehicle/tank boundary, in both directions, over every field this routine uses.
// TI7: Herc's impact timestamp is at or past the end of a Tank.

static inline Point3F *tiAssignP( Point3F *d, const Point3F *s ) { *d = *s; return d; }

//=============================================================================================
//  inc/ssLocoTick.h carries the reading: why the cluster is three functions and not the five it
//  was costed at.
//=============================================================================================

// The Tank's forward vector: its object transform's second row after a rotation about z by the hull
// heading (the pairs of TMat3F::preRotateZ). Returns `out`.
//@ 0x00432050
Point3F *Tank::getForwardVector( Point3F *out )
{
   TMat3F rotated = publishedTransform;
   rotated.preRotateZ( hullHeading );
   Point3F row;
   row.x = rotated.m[ 1 ][ 0 ];
   row.y = rotated.m[ 1 ][ 1 ];
   row.z = rotated.m[ 1 ][ 2 ];
   out->x = row.x;
   out->y = row.y;
   out->z = row.z;
   return out;
}

// The aimed mount's world transform: the aim matrix (the Euler angles and the aim point) on the
// level-0 node transform of the aim node, on the object's own transform. The same chain as Flyer's,
// without its server test.
//@ 0x00432180
void Tank::computeAimedMountWorldTransform( TMat3F *out )
{
   esShapeInstance->setDetailLevel( 0 );
   esShapeInstance->commitDetailLevelAndUpdate();
   TMat3F mount;
   mount = esShapeInstance->getTransform( aimNodeIndex );
   TMat3F aim( (const EulerF &) weaponAimAngles, cockpitPoint );
   TMat3F mounted;
   m_mul( aim, mount, &mounted );
   m_mul( mounted, publishedTransform, out );
}


//=============================================================================================
//
//   187 code bytes + an 8-byte pool
//
//=============================================================================================
//
// The float return is the whole point.  All four `ret` sites leave st(0) loaded, and the byte
// store is a side effect on ONE of the four paths.
//
// a stack adjust and two pops are an 8-byte scratch frame, NOT arguments; the function takes
// nothing beyond slot 1 and ends in a bare `ret`.
float Tank::computeClampedTurnStep()
{
   // lands HERE rather than continuing.
   if( SS_LS_FABS( hullHeading ) < SS_DEGREES( 1.0 ) )
   {
      steerLatch = 0;
      return 0.0f;
   }

   const float x = -hullHeading / snapshotTimeSlice.lastElapsed;

   // On the definition, not on the vehicle.
   const float lim = static_cast< TankDefinition * >( vehicleDefinition )->rotLimit;

   if( SS_LS_FABS( x ) > lim )
   {
      if( hullHeading > 0.0f )
         return -lim * snapshotTimeSlice.lastElapsed;
      return lim * snapshotTimeSlice.lastElapsed;
   }

   return -hullHeading;
}

// __fastcall, `this` in a register. The 8-byte scratch frame holds the two float locals below; it is not
// an argument area. Both are declared `float` on purpose: the compiler spills each one through a dword
// slot and reloads it, so every intermediate is rounded to float before the next test reads it. Holding
// either in a double (what an unspilled expression does) would compare an unrounded value against pi
// and change which side of the boundary it falls on.
//@WRITTEN 0x004322fc Tank::applyTwoTimerRates
void Tank::applyTwoTimerRates()
{
   // The pitch axis. The store is outside every guard in the function, so the pitch step is rewritten
   // on every call, including the calls that do nothing else at all.
   TimedTransition *pitchAxis = controlAxes[ 3 ];
   lookPitchStep = ssAxisSample( pitchAxis )
          * pitchAxis->sampleScale
          * aimLimits.x;

   // The yaw axis is not scaled by the aim limit; only the pitch is.
   TimedTransition *yawAxis = controlAxes[ 2 ];
   float step = ssAxisSample( yawAxis ) * yawAxis->sampleScale;

   // The latch compares floats for equality. An equal step is replaced by the clamped turn step and the
   // latch stays set; an unequal step clears the latch.
   if( steerLatch != 0 )
   {
      if( step == steerHold )
         step = computeClampedTurnStep();
      else
         steerLatch = 0;
   }

   // Against 0.0f as a float; the branch skips the entire remainder (a NaN takes it too).
   if( step != 0.0f )
   {
      // The yaw step is consumed: cleared from the axis so the next tick does not fold it in a second
      // time. The heading is re-read below.
      ssAxisClearCurrent( controlAxes[ 2 ] );

      float wrapped = hullHeading + step;

      // THE WRAP.  The tests are against doubles and the addend is a float.  IT IS AN `if / else if`,
      // Not a loop: at most ONE correction is applied, so a value more than 2*pi out of range comes
      // back still out of range.  The operand order is the original order (`fsubr`, and `fadd`).
      if( wrapped > M_PI )
         wrapped -= 2.0f * (float) M_PI;
      else if( wrapped < -M_PI )
         wrapped = 2.0f * (float) M_PI + wrapped;

      requestedHeading = wrapped;
      headingRequested = 1;
   }
}


//---------------------------------------------------------------------------------------------
// 28 bytes, tickAt30Hz_i001 -- THE TANK'S TICK SHIM: now Tank::tickAt30Hz in tank.cpp (a typed member, the one place a Tank's
// 30 Hz tick is reached from).  It calls Tank::advanceObjectTick above.
//---------------------------------------------------------------------------------------------

//@WRITTEN 0x004323f0 Tank::updateEyeTransform
void Tank::updateEyeTransform()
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
         SimCameraOrbit *orbit = (SimCameraOrbit *)manager->findObject( "orbitCamera" );
         if( !orbit ) return;
         orbit->setTarget( this );
         Console->evaluate( "focusCamera(\"orbitCamera\");", true );
         orbit->startAxisTransitions();
         return;
      }
   }
   else
   {
      TS::ShapeInstance::NodeInstance *node = esShapeInstance->getNode( aimNodeIndex );
      node->animateThis( esShapeInstance );
      baseTransform = *node->fpTransform;
   }
   EulerF *angles = (EulerF *)&aimAngles;
   const Point3F &eyePoint = cockpitPoint;
   lookRotation.p = eyePoint;
   // As in Herc::updateEyeTransform: the original call reads the three aim floats as Euler angles.
   angles->makeMatrix( &lookRotation );
   lookRotation.flags |= TMat3F::Matrix_HasTranslation;
   m_mul( lookRotation, baseTransform, &composed );
   m_mul( composed, publishedTransform, &eyeTransform );
   eyeTransform.normalize();
}

//---------------------------------------------------------------------------------------------
// Whether the camera is within a unit of the eye: sets the render image's detail byte.
//@ 0x004327a0
void Tank::updateViewpointNear( TSRenderContext *context )
{
   const Point3F &cameraPoint = context->getCamera()->getTCW().p;
   const Point3F &eyePoint = eyeTransform.p;
   if( ( cameraPoint.x - eyePoint.x ) * ( cameraPoint.x - eyePoint.x ) +
       ( cameraPoint.y - eyePoint.y ) * ( cameraPoint.y - eyePoint.y ) +
       ( cameraPoint.z - eyePoint.z ) * ( cameraPoint.z - eyePoint.z ) < 1.0f )
      clientRenderImage->animationDetailEnabled = 1;
   else
      clientRenderImage->animationDetailEnabled = 0;
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0043280c Tank::initializeCockpitNodes
void Tank::initializeCockpitNodes()
{
   if( vehicleDefinition->restricted )
      return;

   Vehicle::initializeCockpitNodes();
   modelInstance()->fRootDeltaTransform.identity();
   for( Int32 detail = 0; detail < shapeHandle->fDetails.size(); detail++ )
   {
      modelInstance()->setDetailLevel( detail );
      modelInstance()->commitDetailLevelAndUpdate();
   }

   // stable build: a shape without head0 (stock took node -1) has a head that turns nothing
   const Int32 headNode = modelInstance()->getShape().findNode( "head0" );
   TS::ShapeInstance::NodeInstance *node;
   if( headNode < 0 )
   {
      static TMat3F noHead( true );
      headTransform = &noHead;
      return;
   }
   node = modelInstance()->getNode( headNode );
#line 263
   headTransform = node->fpTransform;
   node->fActive = false;
#ifdef __clang__
   static char headName[] = "head ";         // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
   char *headName = "head ";
#endif
#line 266
   headName[ 4 ] = 0;
   for( ;; )
   {
      Int32 index = modelInstance()->getShape().findNode( headName );
      if( index == -1 )
         break;
      node = modelInstance()->getNode( index );
      node->fpTransform = headTransform;
      node->fActive = false;
      for( TS::ShapeInstance::NodeInstance *child = node->fpChild; child; child = child->fpNext )
         child->fpParentTransform = headTransform;
      if( headName[ 4 ] == 0 )
         headName[ 4 ] = '0';
      else
         headName[ 4 ]++;
   }
}

