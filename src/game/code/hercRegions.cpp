//
// hercRegions.cpp -- eight of the original class Herc's thirty-THREE own vtable slots.
//
// This file carries the code.
//
// Every offset and every constant below is followed by the va of the instruction it came from.
#include <grdFile.h>        // its default-argument literals (.dtb .dtf .sae) open the string pool
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hercRegions.h>
#include <herc.h>
#include <ssAiManeuver.h>
#include <ssTags.h>
#include <simGame.h>
#include <soundFX.h>
#include <ssHercQuery.h>
#include <aiBayesNet.h>
class Vehicle;
class Herc;

using namespace SSHercSlotLayout;


//@WRITTEN 0x004a32cc Herc::getRegionPoint
void Herc::getRegionPoint( Int32 code, Point3F *out )
{
   switch( code )
   {
      case SS_AI_AIM_BODY: code = SSHCRegionCode2; break;
      case SS_AI_AIM_LEFT_BODY: code = SSHCRegionCode0; break;
      case SS_AI_AIM_RIGHT_BODY: code = SSHCRegionCode1; break;
   }
   Vehicle::getRegionPoint( code, out );
}


// The application-specific object types: bits 12 and 13 (simObjectTypes.h reserves bit 12 up).  Not
// named by the tree; the same pair is tested by Tank's collision slot (ssTankCollision.h).
#define SS_HC_APP_PAIR_OBJECT_TYPES   0x3000
// Repeat window between hard impacts, in seconds.  A macro so it stays a float literal: bcc32 pools literals in _TEXT
// after the function's ret, while a named const float lands in _DATA.
#define SS_HERC_IMPACT_REPEAT_SECONDS 1.7f


//@WRITTEN 0x004a32f4 Herc::processCollision
// The Tank twin's text (Tank::processCollisionImpacts) in pass 1 and in the inlines.  Which inline temporaries get a
// scratch register (pass 1's selfImage, first index copy and object; block A's push-out operands but not block B's)
// follows the control shape of two tests that compile to the same jumps in every form: block B's three tests are one
// `&&` gate (as three `continue`s, B's operands took registers and pass 1's lost theirs), and the area effect is two
// guards and a once-block (as one three-way `&&`, or as three `continue`s and a bare block, pass 1's object and
// selfImage stay in slots).  `if( !a ) if( b && !c )`, `if( !a && b ) if( !c )` and three nested ifs match as well.
bool Herc::processCollision( SimMovement::MovementInfo *info )
{
   SimCollisionInfoList *list = &info->collisionList;

   altVelocity.velocity = lVelocity;

   for( Int32 i = 0; list->size() > i; i++ )
   {
      if( ( (*list)[ i ].object->getType() & SimVehicleObjectType ) == 0 )
         continue;

      VehicleCollisionImage *selfImage  = (VehicleCollisionImage *) info->image;
      VehicleCollisionImage *otherImage = (VehicleCollisionImage *) (*list)[ i ].image;
      CollisionSurface        *first      = &(*list)[ i ].surfaces[ 0 ];

      Point3F selfCentre;
      Point3F otherCentre;
      m_mul( selfImage->sphereImage->center, transform, &selfCentre );
      m_mul( otherImage->sphereImage->center, (*list)[ i ].image->transform, &otherCentre );

      Point3F &nrm = first->normal;
      nrm = selfCentre - otherCentre;

      float lenSq = m_dot( nrm, nrm );
      if( lenSq < 0.001f )
         nrm.set( 0.0f, 0.0f, 1.0f );
      else
         nrm *= 1.0f / m_sqrt( lenSq );

      first->position = selfCentre;

      (*list)[ i ].surfaces.tWorld.identity();
   }

   if( !SimMovement::processCollision( info ) )
      return false;

   altVelocity.active = 1;
   contact = false;

   bool    haveUpNormal = false;
   Point3F upNormal( 0.0f, 0.0f, 0.0f );
   bool    areaDone     = false;

   for( Int32 j = 0; list->size() > j; j++ )
   {
      bool touched = false;
      UInt32 type = (*list)[ j ].object->getType();

      if( type & SimTerrainObjectType )
      {
         contact = true;
         CollisionSurfaceList &surfaces = (*list)[ j ].surfaces;

         for( Int32 k = 0; k < surfaces.size(); k++ )
         {
            Point3F n;
            m_mul( surfaces[ k ].normal, (RMat3F) surfaces.tWorld, &n );

            if( n.z > upNormal.z )
            {
               upNormal      = n;
               haveUpNormal  = true;
            }

            if( cos( SS_DEGREES( 40.0 ) ) > n.z
                && m_dot( n, altVelocity.velocity ) < 0.0f
                && altVelocity.velocity.z >= 0.0f
                && altVelocity.velocity.x != 0.0f
                && altVelocity.velocity.y != 0.0f
                && ( getManager()->getCurrentTime() - lastHardLandingTime ) > 2.0f )
            {
               touched = true;

               respondToImpact( ImpactHardLanding );

               if( isLocallyOwned() )
               {
                  Point3F contactPoint;
                  m_mul( surfaces[ k ].position, surfaces.tWorld, &contactPoint );

                  Point3F away = transform.p;
                  away -= contactPoint;
                  away.z = 0.0f;
                  away.normalizef();
                  away *= 5.0f;
                  lVelocity += away;
               }
            }

            if( mountState.mountedTypeBytes[ 2 ] & 0x40 )
               continue;
            if( surfaceContactSeen == 0 )
               continue;
            if( !areaDone )
            {
               float over  = lVelocity.z - altVelocity.velocity.z;
               float limit = 20.0f;
               float scale = 40.0f;
               over -= limit;
               if( over > 0.0f )
               {
                  float damage = over * scale;
                  float radius = esShapeInstance->getShape().fRadius * 0.25f;
                  Point3F at;
                  m_mul( surfaces[ k ].position, surfaces.tWorld, &at );
                  applyAreaEffect( &at.x, getId(), radius, damage );
               }
               areaDone = true;
            }
         }
         surfaceContactSeen = 1;
      }

      if( type & SS_HC_APP_PAIR_OBJECT_TYPES )
      {
         CollisionSurfaceList &surfaces = (*list)[ j ].surfaces;
         bool seenOne = false;

         for( Int32 k = 0; k < surfaces.size(); k++ )
         {
            Point3F n;
            m_mul( surfaces[ k ].normal, (RMat3F) surfaces.tWorld, &n );

            if( m_dot( n, altVelocity.velocity ) >= 0.0f )
               continue;

            contact = true;

            if( n.z > upNormal.z )
            {
               haveUpNormal = true;
               upNormal     = n;
            }

            // One gate, as in A, not three `continue`s: the same jumps, but as `continue`s the push-out's inline
            // temporaries below took registers and pass 1's did not (the original has the reverse).
            if( cos( SS_DEGREES( 40.0 ) ) > n.z
                && altVelocity.velocity.x != 0.0f
                && altVelocity.velocity.y != 0.0f )
            {
               touched = true;

               Point3F contactPoint;
               m_mul( surfaces[ k ].position, surfaces.tWorld, &contactPoint );

               colGroundImpact( (*list)[ j ].object, &contactPoint.x, !seenOne );

               if( isLocallyOwned() )
               {
                  Point3F away = transform.p;
                  away -= contactPoint;
                  away.z = 0.0f;
                  away.normalizef();
                  away *= 5.0f;
                  lVelocity += away;
               }

               seenOne = true;
            }
         }
      }
      else if( type & SimVehicleObjectType )
      {
         touched = true;
         colCollisionImpulse( (Vehicle *) (*list)[ j ].object, altVelocity.velocity );
      }

      if( touched )
         taskController->shouldReact( (*list)[ j ].object );
   }

   if( haveUpNormal )
   {
      contactNormal = upNormal;
   }

   if( contact )
      contactTime = getManager()->getCurrentTime();

   altVelocity.active = 0;
   return true;
}


namespace
{
   enum HercImpactSound
   {
      HercImpactSoundGround = IDSFX_HITWALL,   // codes 2 and 3
      HercImpactSoundNotify = IDSFX_HITVEHICLE    // code 4
   };
}

static inline const float &hercMin( const float &a, const float &b ) { return a < b ? a : b; }

// The one dispatch is the hard landing in processCollision above (code 2).  Codes 2 and 3 share a
// sound, code 4 has its own.  Settles the vehicle (clears the throttle, target speed and desired
// speed, caps the vertical velocity at zero, moves the movement mode to 2), and on a client, more
// than 1.7 s after its previous impact, kicks the vehicle back along its own negated velocity and
// plays the impact sound.  Then the base class's.
//@WRITTEN 0x004a3eb0 Herc::respondToImpact
void Herc::respondToImpact( Int32 code )
{

   const float previousImpactTime = lastHardLandingTime;
   lastHardLandingTime = getManager()->getCurrentTime();

   throttleCommand = 0;
   targetSpeed = 0;
   desiredSpeed = 0.0f;

   if( movementMode != MoveWalk && lVelocity.y != 0.0f )
   {
      nextMovementMode = MoveWalk;
      applyAnimSequenceChange( true );
   }

   lVelocity.z = hercMin( 0.0f, lVelocity.z );
   nextMovementMode = MoveStand;

   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
   {
      if( lastHardLandingTime - previousImpactTime > SS_HERC_IMPACT_REPEAT_SECONDS )
      {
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
               Vector3F silentGround;
               silentGround.set( 0.0f, 0.0f, 0.0f );
               Sfx::Manager *sfx = (Sfx::Manager *) mgr->findObject( SimSoundFXObjectId );
               if( sfx )
                  sfx->playAt( HercImpactSoundGround, xf, silentGround );
               break;
            }
            case ImpactVehicle:
            {
               SimManager *mgr = getManager();
               const TMat3F &xf = publishedTransform;
               Vector3F silentNotify;
               silentNotify.set( 0.0f, 0.0f, 0.0f );
               Sfx::Manager *sfx = (Sfx::Manager *) mgr->findObject( SimSoundFXObjectId );
               if( sfx )
                  sfx->playAt( HercImpactSoundNotify, xf, silentNotify );
               break;
            }
         }
      }
   }

   Vehicle::respondToImpact( code );
}

// The Herc twin of Tank::initSpawnPhysics: the collision images from the definition's collision
// sphere, the entity box from the shape's bounding sphere, the movement flags, the collision mask,
// the friction console variable and the definition's mass, the root container, and the Herc's
// contact state.
//@WRITTEN 0x004a405c Herc::initCollisionAndPhysics
void Herc::initCollisionAndPhysics()
{
   collisionImage.createCollisionImages( esShapeInstance,
                                               SimGame::get()->getManager( SimGame::SERVER ) == getManager(),
                                               vehicleDefinition->collisionCenter,
                                               vehicleDefinition->collisionRadius );

   const float radius = esShapeInstance->getShape().fRadius;
   const Point3F center = esShapeInstance->getShape().fCenter;

   boundingBox.fMin.set( -radius, -radius, -radius );
   boundingBox.fMin += center;


   boundingBox.fMax.set( radius, radius, radius );
   boundingBox.fMax += center;


   altVelocity.active = 0;

   movementFlags |= UseFriction;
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

   coefficient.friction = Console->getFloatVariable( "Herc::friction", 2.0f );
   coefficient.mass = vehicleDefinition->mass;

   {
      SimContainer *root = 0;
      root = findObject( getManager(), 7, root );
      root->addObject( this );
   }

   contactTime   = 0.0f;
   lastDesiredVelocity.set( 0.0f, 0.0f, 0.0f );
   contactNormal.set( 0.0f, 0.0f, 1.0f );
}


//-------------------------------------------------------------------------------------------------
// The damage-region slot and its scratch vector live here, not in ssHercObject.cpp, because the original vector's
// initialiser belongs to THIS original TU: declared beside the class's persist-tag registration, its
// construction merged into that registration's initialiser and the registration had no twin.
//-------------------------------------------------------------------------------------------------

static Vector<int> g_ssHercRegionScratch;

//@WRITTEN 0x004a4258 Herc::initializeDamageRegions
void Herc::initializeDamageRegions()
{
   buildDamageRegionNodeTables( SS_HERC_REGION_FIRST, SS_HERC_REGION_LAST,
                                SS_HERC_EXCLUDED_DETAIL_COUNT );
   vitalRegions[ 2 - firstDamageRegion ] = false;
   vitalRegions[ 3 - firstDamageRegion ] = false;
   vitalRegions[ SS_HERC_REGION_LAST - firstDamageRegion ] = false;
   regionSoundIds = &g_ssHercRegionScratch;
   if( g_ssHercRegionScratch.empty() )
      for( Int32 i = 0; i < damageRegionCount; i++ )
         g_ssHercRegionScratch.push_back( 0 );
}

// The transform, raised to the collision sphere's centre height.  Nothing in the image calls it
//@WRITTEN 0x004a4318 Herc::answerObjectTransformQuery
bool Herc::answerObjectTransformQuery( SimObjectTransformQuery *query )
{
   query->tmat = publishedTransform;
   query->tmat.p.z += vehicleDefinition->collisionCenter.z;
   return true;
}

//@WRITTEN 0x004a4340 Herc::queryMountNode
bool Herc::queryMountNode(SSMountNodeQuery *query)
{
   copyTransformAndVelocityToRecord( query );
   if (movementMode == MoveCrouch && cockpitNodeIndex != NoCockpit && cockpitDetailIndex != NoCockpit) {
      esShapeInstance->animateDetail(cockpitDetailIndex);
      query->nodePosition = esShapeInstance->getTransform(cockpitNodeIndex).p;
   } else {
      query->nodePosition.z += 0.0f;
   }
   return true;
}

//@WRITTEN 0x004a43c4 Herc::addForce
bool Herc::addForce( int ftype, const Point3F &vector, bool ignoreMass )
{
   Point3F force = vector;
   if( ftype == SimMovementGravityForce )
      force *= 2.5f;
   return SimMovement::addForce( ftype, force, ignoreMass );
}
