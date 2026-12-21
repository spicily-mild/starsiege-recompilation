//
// ssTankImpacts.cpp -- the Tank module that starts (axis-first header statics): collision impacts, impact response, recoil, spawn physics, damage regions, addForce.
// Split from ssTankPhysics.cpp, whose unit ends.
//

#include <grdFile.h>                 // the pool opens .dtb .dtf .sae
#include <ssAngles.h>
#include <ssControlAxisQueries.h> // the module's header statics, axis first
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <sim.h>
#include <ml.h>

#include <ssLocoTick.h>
#include <ssAnimTick.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>
#include <aiBayesNet.h>
#include <tank.h>
#include <ssOnAddInit.h>
#include <ssControlAxis.h>
#include <ssTankCollision.h>
#include <ssTankImpact.h>
#include <ssTankRecoil.h>
#include <ssAreaDetach.h>
#include <vehicleCollision.h>
#include <ssTimeSliceGates.h>
#include <ssShapeNodes.h>
#include <ssShapeInstance.h>
#include <simCameraOrbit.h>
#include <SimPartDebris.h>
#include <ssHercQuery.h>
#include <ssVehiclePack.h>
#include <ssActionCoordinator.h>
#include <console.h>
#include <m_euler.h>
#include <m_mul.h>
#include <m_base.h>
#include <m_dot.h>
#include <soundFX.h>
#include <simEv.h>
#include <simResource.h>
#include <ts_RenderContext.h>
#include <ts_camera.h>
#include <vehicleRenderImage.h>
#include <simAction.h>
#include <esfObjectTypes.h>
#include <ssVehicleDefClasses.h>
#include <math.h>
#include <simGame.h>
class Vehicle;
class Tank;

using namespace SSTankCollisionLayout;
using namespace SSTankImpactLayout;
using namespace SSTankRecoilLayout;

// Tank::processCollisionImpacts (a vtable slot, reached through a thunk): the Tank's
// collision response. Stamps the entry time (the Herc has no such store), rewrites surface 0 of
// every vehicle contact, runs SimMovement::processCollision (returning false if that does), then
// reacts to terrain and application-type contacts and hands the target position to the ground
// normal sampler. Returns bool.
//@WRITTEN 0x00432a30 Tank::processCollisionImpacts
bool Tank::processCollisionImpacts( SimMovement::MovementInfo *info )
{
   this->collisionEntryTime = this->getManager()->getCurrentTime();

   SimCollisionInfoList *list = &info->collisionList;

   // The velocity as it was on entry. Every dot product below uses this snapshot, not the live
   // velocity, which pass 1, the base and the push-outs all change.
   this->altVelocity.velocity = this->lVelocity;


   // Pass 1: rewrite surface 0 of every vehicle contact. The count is re-read every iteration.
   {
      for ( Int32 i = 0; list->size() > i; i++ )
      {
         // SimVehicleObjectType is read through the temporary getType() returns, not a local.
         if ( ( (*list)[ i ].object->getType() & SSTKC_TypeVehicle ) == 0 )
            continue;

         VehicleCollisionImage *ourImage   = (VehicleCollisionImage *) info->image;
         VehicleCollisionImage *otherImage = (VehicleCollisionImage *) (*list)[ i ].image;


         // surfaces[0]; the RVector's array, not an index computation -- k is 0 here.
         CollisionSurface *surface0 = &(*list)[ i ].surfaces[ 0 ];

         Point3F ourWorld;
         Point3F otherWorld;

         // The first multiply takes this object's own live transform, the second the other image's.
         m_mul( ourImage->sphereImage->center, this->transform, &ourWorld );
         m_mul( otherImage->sphereImage->center, (*list)[ i ].image->transform, &otherWorld );

         Point3F &normal0 = surface0->normal;
         normal0 = ourWorld - otherWorld;

         float lenSq = m_dot( normal0, normal0 );

         // The squared length is tested against 0.001f, with a unit +Z fallback.
         if ( lenSq < SSTKC_NormalEpsilon )
         {
            normal0.set( 0.0f, 0.0f, 1.0f );
         }
         else
         {
            // A true sqrt and a divide, not normalizef (an approximation with no epsilon).
            normal0 *= SSTKC_One / m_sqrt( lenSq );
         }

         surface0->position = ourWorld;

         // The list's tWorld is set to the identity.
         (*list)[ i ].surfaces.tWorld.identity();
      }
   }

   // The base runs in the middle.
   if ( !this->SimMovement::processCollision( info ) )
      return false;

   this->altVelocity.active = 1;
   this->contact = false;

   // These locals are initialised once, outside the loop, so the area effect fires at most once
   // per call rather than once per collision info.

   // Written three times and never read (a dead store kept for the bytes): on the Herc the
   // flag gates a publish of the best normal; the Tank delegates that in the close-out.
   bool publishedNormal = false;

   Point3F bestNormal;
   bestNormal.x = 0.0f;
   bestNormal.y = 0.0f;
   bestNormal.z = 0.0f;

   bool areaEffectDone = false;

   // Pass 3: the same loop shape as pass 1, the count re-read every iteration.
   {
      for ( Int32 i = 0; list->size() > i; i++ )
      {
         bool reacted = false;

         UInt32 type = (*list)[ i ].object->getType();

         // Block A, terrain contacts. It is not an `else` of B: a contact that is both takes A and
         // then B.
         if ( ( type & SSTKC_TypeTerrain ) != 0 )
         {
            this->contact = true;

            CollisionSurfaceList &slist = (*list)[ i ].surfaces;
            Int32 k;

            for ( k = 0; k < slist.size(); k++ )
            {
               // The rotation is applied through a copy of tWorld, not an alias.
               Point3F worldN;
               m_mul( slist[ k ].normal, (RMat3F) slist.tWorld, &worldN );

               // A tests the height first. A surface that does not beat the running best skips
               // the whole block, including the area effect.
               if ( !( worldN.z > bestNormal.z ) )
                  continue;

               bestNormal = worldN;
               publishedNormal = true;

               // The hard-landing gate: five tests in the original order. The order is observable
               // through the dot product, which is a call (the Herc asks for it before the z
               // test, the Tank after).
               if ( cos( SS_DEGREES( 40.0 ) /* 40 degrees */ ) > bestNormal.z
                    && !( this->altVelocity.velocity.z < SSTKC_Zero )
                    && m_dot( bestNormal, this->altVelocity.velocity ) < SSTKC_Zero
                    && this->altVelocity.velocity.x != SSTKC_Zero
                    && this->altVelocity.velocity.y != SSTKC_Zero
                    && ( this->getManager()->getCurrentTime() - this->impactTime ) > SSTKC_ImpactCooldown )
               {
                  // A virtual call through the receiver's own table.
                  this->respondToImpact( ImpactHardLanding );
                  reacted = true;

                  if ( this->isLocallyOwned() )
                  {
                     Point3F wp;
                     m_mul( slist[ k ].position, slist.tWorld, &wp );

                     // Away from the contact and horizontal: z is zeroed before the normalise, so
                     // the push has no vertical part.
                     Point3F dir = this->transform.p;
                     dir -= wp;
                     dir.z = 0.0f;

                     dir.normalizef();

                     dir *= SSTKC_PushOutSpeed;
                     this->lVelocity += dir;
                  }
               }

               // The area effect: reached whether or not the gate above fired, but only from
               // inside the "new best normal" branch, and at most once per call.
               if ( ( this->mountState.mountedTypeBytes[ 2 ] & SSTKC_MountedAntiGravGeneratorByte ) != 0 )
                  continue;
               if ( this->surfaceContactSeen == 0 )
                  continue;
               if ( areaEffectDone )
                  continue;

               {
                  // The live vertical velocity minus the entry one: how much this collision has
                  // already changed it.
                  float dz = this->lVelocity.z - this->altVelocity.velocity.z;

                  // Both numbers are stored to locals first. The Herc's scale is 40.0f with its
                  // radius quartered; the Tank's is 30.0f with the raw radius.
                  float threshold = 20.0f;  /* SSTKC_AreaThreshold */
                  float scale     = 30.0f;  /* SSTKC_AreaDamageScale */
                  dz -= threshold;

                  if ( dz > SSTKC_Zero )
                  {
                     float damage = dz * scale;
                     float radius = this->esShapeInstance->getShape().fRadius;
                     Point3F wp;
                     m_mul( slist[ k ].position, slist.tWorld, &wp );

                     this->applyAreaEffect( &wp.x, this->getId(), radius, damage );
                  }
               }

               areaEffectDone = true;
            }

            this->surfaceContactSeen = 1;
         }

         // Block B, the two application-specific type bits. It is an `else` of C: a contact that
         // is both app-type and vehicle takes B and never C.
         if ( ( type & SSTKC_TypeAppPair ) != 0 )
         {
            CollisionSurfaceList &slist = (*list)[ i ].surfaces;
            bool  seenSurface = false;
            Int32 k;

            for ( k = 0; k < slist.size(); k++ )
            {
               Point3F worldN;
               m_mul( slist[ k ].normal, (RMat3F) slist.tWorld, &worldN );

               // B tests the dot product first where A tests the height first, and its `continue`
               // skips the best-normal update as well: a surface the entry velocity is moving
               // away from can become the best normal in A and never in B.
               if ( !( m_dot( worldN, this->altVelocity.velocity ) < SSTKC_Zero ) )
                  continue;

               this->contact = true;

               if ( worldN.z > bestNormal.z )
               {
                  // Set before the penetration test, not after: a surface that fails the 0.25f
                  // test still marks this collision info as reacted.
                  reacted = true;

                  Point3F wp;
                  m_mul( slist[ k ].position, slist.tWorld, &wp );

                  // How far the contact point is in front of the object's own starting transform
                  // (MovementInfo's last good position), measured along the surface normal.
                  float ahead  = m_dot( wp, worldN );
                  float behind = m_dot( info->transform->p, worldN );

                  // 0.25f is a distance here; on the Herc the same value is the area-effect radius scale.
                  if ( ahead - behind < SSTKC_PenetrationGap )
                  {
                     publishedNormal = true;
                     bestNormal = worldN;
                  }
               }

               // B compares the angle against the current surface's normal, not the running best
               // (A compares against the best).
               if ( !( cos( SS_DEGREES( 40.0 ) /* 40 degrees */ ) > worldN.z ) )
                  continue;
               if ( this->altVelocity.velocity.x == SSTKC_Zero )
                  continue;
               if ( this->altVelocity.velocity.y == SSTKC_Zero )
                  continue;

               // B has no cooldown and no respondToImpact dispatch; only A rate-limits.
               {
                  Point3F wp;
                  m_mul( slist[ k ].position, slist.tWorld, &wp );

                  // The last argument is "is this the first surface", the seen flag inverted.
                  this->colGroundImpact( (*list)[ i ].object, &wp.x, !seenSurface );

                  if ( this->isLocallyOwned() )
                  {
                     Point3F dir = this->transform.p;
                     dir -= wp;
                     dir.z = 0.0f;

                     dir.normalizef();

                     dir *= SSTKC_PushOutSpeed;
                     this->lVelocity += dir;
                  }

                  seenSurface = true;
               }
            }
         }
         // Block C, vehicle contacts: reached only when block B did not run.
         else if ( ( type & SSTKC_TypeVehicle ) != 0 )
         {
            // A second dead store, kept for the bytes like publishedNormal.
            bool vehicleContact = true;

            this->colCollisionImpulse( (Vehicle *) (*list)[ i ].object, this->altVelocity.velocity );
         }

         // Per collision info; the answer is discarded. The receiver is the AI task object, not
         // the tank.
         if ( reacted )
            this->taskController->shouldReact( (*list)[ i ].object );
      }
   }

   if ( this->contact )
      this->contactTime = this->getManager()->getCurrentTime();

   this->altVelocity.active = 0;

   // The Herc stores its own best normal here; the Tank hands the target transform's position to
   // a separate routine that runs its own terrain probe and downward ray. The third argument 0
   // selects its hard-set path, so the publish is unconditional and bestNormal and
   // publishedNormal have no consumer: those stores stay dead.
   this->sampleGroundNormalSmoothed(
                                   &info->target->p.x,
                                   0 );

   return true;
}

// The original min(): `a < b ? a : b` over references, the zero materialised in a stack slot.
static inline const float &tiMin( const float &a, const float &b ) { return a < b ? a : b; }

// Tank::respondToImpact: zeroes the speed commands and, except for
// code 4, the velocity. The reaction below runs only on a ghost (the manager tests are made twice
// and cached nothing, with opposite senses): a sound after a 1.5 s re-impact window (the Herc's is
// 1.7). Every path ends in Vehicle::respondToImpact.
//@WRITTEN 0x004336b4 Tank::respondToImpact
void Tank::respondToImpact( Int32 code )
{

   if( code != ImpactVehicle )
      lVelocity.set( 0, 0, 0 );

   targetSpeed = 0;
   throttleCommand = 0;
   desiredSpeed = 0.0f;

   lVelocity.z = tiMin( 0.0f, lVelocity.z );
   lastDesiredVelocity.set( 0, 0, 0 );

   if( getManager() == SimGame::get()->getManager( SimGame::SERVER ) )
      if( ( mountState.mountedTypeBytes[ 2 ] & FlagLocalStamp ) != 0 )
         impactTime = getManager()->getCurrentTime();

   if( getManager() != SimGame::get()->getManager( SimGame::SERVER ) )
   {
      if( getManager()->getCurrentTime() - impactTime > 1.5f )
      {
         impactTime = getManager()->getCurrentTime();


         Point3F recoil = lVelocity;
         recoil.neg();
         setImpactDirection( &recoil );

         switch( code )
         {
            case ImpactHardLanding:
            case ImpactWall:
            {
               SimManager *mgr = getManager();
               const TMat3F &xf = publishedTransform;
               Point3F silentA;
               silentA.set( 0, 0, 0 );
               Sfx::Manager *sfx = (Sfx::Manager *) mgr->findObject( SfxSubsystemId );
               if( sfx )
                  sfx->playAt( SoundImpactA, xf, silentA );
               break;
            }
            case ImpactVehicle:
            {
               SimManager *mgr = getManager();
               const TMat3F &xf = publishedTransform;
               Point3F silentB;
               silentB.set( 0, 0, 0 );
               Sfx::Manager *sfx = (Sfx::Manager *) mgr->findObject( SfxSubsystemId );
               if( sfx )
                  sfx->playAt( SoundImpactB, xf, silentB );
               break;
            }
         }
      }
   }

   Vehicle::respondToImpact( code );
}

// Tank::setImpactDirection: turns the impact direction into hull space (through the
// inverse hull-yaw matrix and the inverse transform), normalises it into impactDirection and
// raises the impact-direction mask bit. Returns void.
//@WRITTEN 0x0043387c Tank::setImpactDirection
void Tank::setImpactDirection( const Point3F *dir )
{
   Point3F  local;
   EulerF   hullYaw( 0, 0, hullHeading );
   RMat3F   yaw;


   // The EulerF is built with integer moves, not `hullYaw.set( 0, 0, angle )`: the field is
   // copied as a dword, so a negative zero or a NaN arrives bit for bit.
   hullYaw.makeMatrix( &yaw );

   // RMat3F::inverse(), inlined whole. Its long arm (adjoint, determinant) cannot execute:
   // m_RMat3F_set clears Matrix_HasScale on every path, so the transpose arm is always taken.
   yaw.inverse();

   // The copy of invTransform is a temporary of the first multiply's argument list (a slice of
   // the tank's transform), made after `*dir` is bound.
   // The second multiply, through the inverted yaw, is what the Tank adds to Vehicle's body.
   m_mul( *dir, RMat3F( invTransform ), &local );
   m_mul( local, yaw, &impactDirection );

   // normalizef has no epsilon; on every path observed the input is a zero vector, and a zero
   // length gives finite signed zeros, not a NaN. No guard is added.
   impactDirection.normalizef();

   // Bit 17.
   setMaskBits( MaskImpactDir );
}

// Tank::initSpawnPhysics: the Tank's twin of the Herc's and Flyer's, called from
// spawnIntoWorld. The collision images come from the definition's sphere; the bounding box is the
// shape's bounding sphere as a cube about its centre; then the movement flags, the collision mask
// (0 on a ghost, else 0x3a16 with force bit 1), the mass, the root container (object 7) and the
// Tank's own ground-normal block.
//@WRITTEN 0x00433b1c Tank::initSpawnPhysics
void Tank::initSpawnPhysics()
{
   collisionImage.createCollisionImages( modelInstance(),
                                            SimGame::get()->getManager( SimGame::SERVER ) == manager,
                                            vehicleDefinition->collisionCenter,
                                            vehicleDefinition->collisionRadius );

   const float radius = modelInstance()->getShape().fRadius;
   const Point3F center = modelInstance()->getShape().fCenter;

   boundingBox.fMin.set( -radius, -radius, -radius );
   boundingBox.fMin += center;
   boundingBox.fMax.set( radius, radius, radius );
   boundingBox.fMax += center;

   movementFlags |= UseFriction;                                                                     // four separate read-modify-writes
   movementFlags &= ~UseElasticity;
   movementFlags |= UseAngulerVelocity;
   movementFlags |= UseDrag;
   coefficient.drag = 1.0f;

   if( isGhost() )
      collisionMask = 0;
   else
   {
      collisionMask = 0x3a16;
      forceMask |= SimMovementGravityForce;
   }

   setMass( vehicleDefinition->mass );

   {
      // No null test on the root container: the original call dereferences its vtable straight away.
      SimContainer *root = 0;
      root = findObject( manager, 7, root );
      root->addObject( this );
   }

   lastDesiredVelocity.set( 0.0f, 0.0f, 0.0f );
   collisionEntryTime = -1000.0f;
   groundNormal.set( 0.0f, 0.0f, 1.0f );
}

// The damage-region slot's scratch vector; its static initialiser ends this unit.
static Vector<int> g_ssTkRegionScratch;


// Tank's damage-region slot, called by Vehicle::initSpawnedVehicle.
//@WRITTEN 0x00433cf8 Tank::initializeDamageRegions
void Tank::initializeDamageRegions()
{
   buildDamageRegionNodeTables( SS_TANK_REGION_FIRST, SS_TANK_REGION_LAST,
                                SS_TANK_EXCLUDED_DETAIL_COUNT );
   vitalRegions[ 0x15 - firstDamageRegion ] = false;
   vitalRegions[ 0x1a - firstDamageRegion ] = false;
   vitalRegions[ 0x1b - firstDamageRegion ] = false;
   regionSoundIds = &g_ssTkRegionScratch;
   if( g_ssTkRegionScratch.empty() )
      for( Int32 i = 0; i < damageRegionCount; i++ )
         g_ssTkRegionScratch.push_back( 0 );
}

void Tank::getRegionPoint( Int32 code, Point3F *out )
{
   switch( code )
      {
      case SS_AI_AIM_BODY:        code = -15;  break;
      case SS_AI_AIM_LEFT_BODY:   code = -16;  break;
      case SS_AI_AIM_RIGHT_BODY:  code = -18;  break;
      }
   Vehicle::getRegionPoint( code, out );
}

// The transform, raised to the collision sphere's centre height.  Nothing in the image calls it
// (the Flyer and Herc have twins).
//@WRITTEN 0x00433de4 Tank::answerObjectTransformQuery
bool Tank::answerObjectTransformQuery( SimObjectTransformQuery *query )
{
   query->tmat = publishedTransform;
   query->tmat.p.z += vehicleDefinition->collisionCenter.z;
   return true;
}

//@WRITTEN 0x00433e0c Tank::queryMountNode
bool Tank::queryMountNode( SimQuery *query )
{
   copyTransformAndVelocityToRecord( (SSMountNodeQuery *) query );
   return true;
}

//---------------------------------------------------------------------------------------------
// Tank::addForce, 83 B, a vtable slot (SimMovement::addForce; the callee pops the defaulted bool).  The force
// is copied aside; a force of type 1 is scaled by 2.5f; then the base takes it.
//@WRITTEN 0x00433e14 Tank::addForce
bool Tank::addForce( int ftype, const Point3F &vector, bool ignoreMass )
{
   Point3F force = vector;
   if( ftype == 1 )
      force *= 2.5f;
   return SimMovement::addForce( ftype, force, ignoreMass );
}

