// Original Projectile recovery. Production registration and exact-image gates are separate checks.
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simTerrain.h>
#include <projectile.h>
#include <esfObjectTypes.h>
#include <ssProjectileGhost.h>
#include <ssProjectile.h>
#include <ssFxDetail.h>
#include <ssAreaDamage.h>
#include <smokePuff.h>
#include <netGhostManager.h>
#include <ssHercQuery.h>
#include <ssVehicleClass.h>
#include <staticBase.h>
#include <simGame.h>
#include <grdcollision.h>
#include <ssHudManager.h>
#include <ssActionCoordinator.h>
#include <forceScopeHandler.h>
#include <simExplosion.h>
#include <simdebris.h>
#include <soundFX.h>
#include <g_surfac.h>
#include <FearPlayerPSC.h>
#include <ssAngles.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 29

void deliverBlastToObjects( const Point3F *centre, const Point3F *baseDir, SimDamageEvent *ev,
                            float radius, float impulseScale, SimContainerList *candidates,
                            SimManager *manager );

// The original image has a 4-byte 1.0f at the head of this unit's data that nothing refers to; its original
// declaration is unknown (added by the maintainer's ruling of 2026-11-25 so that the linked image has it).
static float sUnknownData_projectile = 1.0f;

VectorPtr<SSProjectileDefinitionRecord*> gSsProjectileDefinitions; // default block size5; no artificial record-count limit

//@WRITTEN 0x00449a84 findProjectileDefinitionRecord
SSProjectileDefinitionRecord *findProjectileDefinitionRecord(Int32 id)
{
   for( Int32 i=0; i<gSsProjectileDefinitions.size(); ++i )
      if( gSsProjectileDefinitions[i]->id == id )
         return gSsProjectileDefinitions[i];
   return 0;
}

//@ 0x00449ab8
Projectile::Projectile( Int32 id, const TMat3F &muzzle, const Point3F &velocity, SimObjectId ownerId )
{
   initializeProjectileFields();
   definitionId = id;
   definitionRecord = findProjectileDefinitionRecord( definitionId );
   ownerObjectId = ownerId;
   forcePosition( muzzle );
   setShooterVelocity( velocity );
}

//@ 0x00449bc0
Projectile::Projectile( Int32 id, const TMat3F &muzzle, SimObjectId ownerId )
{
   initializeProjectileFields();
   definitionId = id;
   definitionRecord = findProjectileDefinitionRecord( definitionId );
   ownerObjectId = ownerId;
   forcePosition( muzzle );
}

Projectile::Projectile()
{
   initializeProjectileFields();
}

// The arming gate every motion step re-tests: an unarmed-capable definition must be armed,
// not suppressed, and past its owner range when it has one.
static inline bool projectileGateOpen( const Projectile *p )
{
   return !p->definitionRecord->gatedByArming
      || ( p->armed && !p->suppressed
           && ( !p->definitionRecord->gatedByOwnerRange || p->ownerRangeLatch ) );
}

static inline bool projectileHasThrust( const SSProjectileDefinitionRecord *d )
{
   return d->acceleration > 0.0f;
}



// Shared source-admission mask. The remaining application bits have no recovered names.
enum { ssProjectileSourceTypeMask = SimVehicleObjectType | 0x00804000 };

// The file's data, in the original order.
// The sweep masks are shared with ESBeam::transform (ssBeam.cpp), the blast mask with
// StaticShape::postBlastIfDamageThresholdMet (ssAreaDamage.h).
UInt32 gProjectileSweepMask = 0x01003202;
UInt32 gProjectileSweepMaskGround = 0x00003202;
UInt32 ssProjectileCollisionMask = 0x00003002;
static UInt32 gProjectileObstructionMask = 0x200;
UInt32 gProjectileBlastMask = 0x01001200;
float ssFxSmokeDustDetail = 1.0f;
static UInt32 ssProjectilePreviewGateId = 0; // read and written only by Projectile::onAdd
UInt32 ssProjectilePreviewObjectId = 0;

// Camera arm literals.  They stay macros:
// a const float variable is a separate data reference, not an entry in the code-segment pool.
#define SS_PROJECTILE_CAMERA_NEGLIGIBLE_SQUARE 1.0e-12f
#define SS_PROJECTILE_CAMERA_QUARTER_TURN SS_DEGREES( 90.0 )

// The "no usable heading" test, one inline per component.
inline bool squareNegligible( float component )
{
   return component * component < SS_PROJECTILE_CAMERA_NEGLIGIBLE_SQUARE;
}

inline bool componentsNegligible( const Point3F &vector )
{
   return squareNegligible( vector.x ) && squareNegligible( vector.y ) && squareNegligible( vector.z );
}

// The squared length is stored to a float local and squared again before the
// 1e-12f compare; the original body materialises the result as a byte before testing it.
static inline bool launchDirectionDegenerate( const Point3F &direction )
{
   const float squaredLength = m_asm_dot3( &direction, &direction );
   return squaredLength * squaredLength < SS_LAUNCH_DIR_EPSILON_P4;
}

template<class T> inline const T &pickLesser( const T &a, const T &b )
{
   return ( a < b ) ? a : b;
}
template<class T> inline const T &pickGreater( const T &a, const T &b )
{
   return ( a > b ) ? a : b;
}






//@WRITTEN 0x00449d58 Projectile::bindPreviewControlObject
void Projectile::bindPreviewControlObject()
{
   // Find id 0x28b in this projectile's manager and RTTI-cast to TSControl.
   // The preview-object lookup and shared-id clear happen only when that cast succeeds; the local
   // preview byte is cleared unconditionally at the helper tail.
   SimGui::TSControl *control = dynamic_cast<SimGui::TSControl *>(
      getManager()->findObject( (SimObjectId) SS_AC_HUD_MANAGER_ID ) );
   if( control )
   {
      SimObject *object = getManager()->findObject( ssProjectilePreviewObjectId );
      if( object )
         control->setObject( object, 0 );
      ssProjectilePreviewObjectId = 0;
   }
   previewFlag = 0;
}

//@WRITTEN 0x00449dc0 Projectile::initializeProjectileFields
void Projectile::initializeProjectileFields()
{
   // Common initializer.  The embedded fxRenderImage's actual typed
   // constructor supplies its own vtable, base image fields, and image-member defaults.
   definitionId = 0;
   definitionRecord = 0;
   ownerObjectId = 0xffffffff;
   targetObject = 0;
   targetNotifyRegistered = 0;
   wasApproaching = 0;
   type = 0x100;
   renderImage.shape = 0;
   reservedByte = 0;
   velocityAlreadySet = 0;
   correctionDuration = -1.0f;
   inheritOwnerVelocity = 0;
   collisionMask = 0;
   forceMask = 0;
   damageScale = 1.0f;
   launchTime = 0.0f;
   expiryTime = 0.0f;
   chargeThreshold = 0.0f;
   rateTimeoutAt = 0.0f;
   burnIntervalAt = 0.0f;
   fireTimerState = 0;
   armed = 0;
   suppressed = 0;
   turnRateSelector = 0;
   terminalVelocityLatch = 0;
   ownerRangeLatch = 0;
   leftOwner = 0;
   rollCorrectionSide = 0;
   clearanceFresh = 0;
   fuseLit = 0;
   previewFlag = 0;
   ownerClientId = 0xffffffff;
   alternateArm = 0;
   impactEffectHandedOff = 0;
   dynamicLightSetLatch = 0;
   collisionSphere = 0;
   impactEffectRecorded = 0;
   tracking = 0;
   terminalTurnLatch = 0;
   artilleryRange = 0.0f;
   impactEventPosted = 0;
   netFlags.set( Ghostable );
}

//@WRITTEN 0x00449f00 Projectile::~Projectile
Projectile::~Projectile()
{
   // The destructor invokes the two deleting destructors in order.
   // Resource<TSShape> members then run their typed unlock destructors
   // before compiler-generated SimMovement base destruction.
   // stable build: retail 1.000 (0x448C58) deletes only renderImage.shape,
   // which fxRenderImage::setTranslucent points at one of the two instances; the other one leaks
   // when the translucency flipped while the projectile was alive. Free both, as SmokePuff and
   // DropPod do; renderImage.shape is never set apart from them (the constructor's 0 and
   // setTranslucent), so deleting it as well would be a double free.
   if( renderImage.translucentShape != renderImage.nonTranslucentShape )
      delete renderImage.nonTranslucentShape;
   delete renderImage.translucentShape;
   renderImage.shape = renderImage.translucentShape = renderImage.nonTranslucentShape = 0;
#line 218
   delete collisionSphere;
}

// Shared by this reader and the two artillery arms of the weapon fire step
// : five stores, the source pointer arriving as a hidden argument.
// A shot fired from a moving vehicle inherits the vehicle's velocity when it is moving at all.
//@ 0x00449f90
void Projectile::setShooterVelocity( const Point3F &velocity )
{
   shooterVelocity = velocity;
   inheritOwnerVelocity = m_dot( shooterVelocity, shooterVelocity ) > 1.0f;
}

//@WRITTEN 0x00449fe4 Projectile::latchArtilleryTracking
void Projectile::latchArtilleryTracking( Vehicle *source )
{
   tracking = 1;
   spawnImpactByte = 1;
   spawnImpactSource = source;
   artilleryRange = 0.0f;
   terminalTurnLatch = 0;
}

void Projectile::applyHorizontalVelocityScale( const Point3F &velocity )
{
   // This latch is raised before either branch.
   velocityAlreadySet = 1;

   // The original body reads the constructor-retained definition only after the flag store.
   // Keep that order here so allocation-failure continuation reaches the same first faulting
   // operation, and use the record already held rather than resolving the id again.

   // A forced, untracked shot keeps its full speed in the horizontal plane.
   if( !tracking && definitionRecord->appliesForce && !definitionRecord->suppressesForce )
   {
      Point2F horizontal( velocity.x, velocity.y );
      const float horizontalSpeed = horizontal.len();
      const float speed = velocity.len();
      Point3F scaled = velocity;
      scaled *= speed / horizontalSpeed;
      setLinearVelocity( scaled );
   }
   else
      setLinearVelocity( velocity );
}

//@WRITTEN 0x0044a104 Projectile::launchProjectile
void Projectile::launchProjectile()
{
   TMat3F &matrix = transform;
   const float now = getManager()->getCurrentTime();
   spawnTime = now;

   // The velocity-established flag means the velocity was set before launch; the body then
   // copies it into the local and skips the store.
   Point3F launchVelocity;
   if( velocityAlreadySet )
      launchVelocity = getLinearVelocity();
   else
   {
      matrix.getRow( 1, &launchVelocity );
      launchVelocity *= definitionRecord->muzzleSpeed;
      if( inheritOwnerVelocity )
         launchVelocity += shooterVelocity;
      setLinearVelocity( launchVelocity );
   }

   if( definitionRecord->facesCamera )
   {
      matrix.RMat3F::identity();
      forcePosition( matrix );
   }
   else
   {
      // The server derives the facing from the new velocity, the client from the
      // stored forward row.
      Point3F facing;
      if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
      {
         facing = launchVelocity;
         const float length = m_Point3F_len( &launchVelocity );
         if( length > 0.001f )
            facing *= 1.0f / length;
      }
      else
         getTransform().getRow( 1, &facing );

      if( launchDirectionDegenerate( facing ) )
         facing.y = 1.0f;

      renderImageApi().faceDirection( facing );
      renderImageTransform().p = matrix.p;
      renderImageTransform().flags |= RMat3F::Matrix_HasTranslation;
      setPosition( renderImageTransform(), true );
   }

   // The second server-manager test, after setPosition.
   float extent;
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      launchTime = now;
      expiryTime = now + definitionRecord->lifetime;
      if( tracking )
         expiryTime += SS_LAUNCH_TRACKING_LIFE_BONUS;
      extent = SS_LAUNCH_SERVER_EXTENT;
   }
   else
      extent = SS_LAUNCH_CLIENT_EXTENT_SCALE * definitionRecord->maxSpeed;

   // operator new(0x54), constructor only for a non-null result, then radius and
   // centre are written unconditionally.
   collisionSphere = new SimCollisionSphereImage;
   collisionSphere->radius = 1.0f;
   collisionSphere->center.set( 0.0f, 0.0f, 0.0f );
   boundingBox.fMin.set( -extent, -extent, -extent );
   boundingBox.fMax.set( extent, extent, extent );
   terrainClear = 1;

   if( definitionRecord->appliesForce && !definitionRecord->suppressesForce )
      forceMask |= SimMovementGravityForce;
   if( definitionRecord->cruises )
      groundHeight = updateGroundProbe( &groundNormal );
   if( definitionRecord->gatedByArming )
      chargeWeaponEnergyForShot( now );
   else
   {
      fireTimerState = 1;
      armWeaponFireTimers();
   }

   // Client only, positive definition value, and the
   // unidentified global enable byte. TS::Light's setters perform the
   // same member writes plus setFuncs/invalidate calls visible in the original sequence.
   if( manager != SimGame::get()->getManager( SimGame::SERVER ) &&
       definitionRecord->lightRange > 0.0f &&
       ssWeaponDynamicLighting )
   {
      dynamicLight.setType( TS::Light::LightPoint );
      dynamicLight.setIntensity( definitionRecord->lightColour );
      dynamicLight.setRange( definitionRecord->lightRange );
   }
}

//@WRITTEN 0x0044a5e0 Projectile::chargeWeaponEnergyForShot
void Projectile::chargeWeaponEnergyForShot( float now )
{
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      chargeThreshold = now + definitionRecord->armDuration;
      latchChargeReachedFlag( now );
      return;
   }

   if( !armed )
      chargeThreshold += now;

   if( projectileGateOpen( this ) )
   {
      if( definitionRecord->isGuided && !turnRateSelector )
         rateTimeoutAt += now;
      if( !suppressed )
         burnIntervalAt += now;
      fireTimerState = 1;
      armWeaponFireTimers();
   }
   else if( definitionRecord->cruises && definitionRecord->gatedByOwnerRange && ownerRangeLatch )
   {
      refreshGroundClearance();
      forceMask &= ~SimMovementGravityForce;
   }
}

//@WRITTEN 0x0044a710 Projectile::stampSmokeTime
void Projectile::stampSmokeTime()
{
   // Reads the manager's value and stores smokeStamp.
   smokeStamp = getManager()->getCurrentTime();
}

//@WRITTEN 0x0044a720 Projectile::latchChargeReachedFlag
bool Projectile::latchChargeReachedFlag( const float &now )
{
   // Keep its three timer comparisons and their side effects in original order.
   if( armed == 0 )
   {
      if( now >= chargeThreshold )
      {
         armed = 1;
         if( projectileGateOpen( this ) && !armWeaponFireTimers() )
            return false;
      }
   }

   if( definitionRecord->isGuided && !turnRateSelector && now >= rateTimeoutAt )
      turnRateSelector = 1;

   if( !suppressed && now >= burnIntervalAt )
   {
      if( projectileGateOpen( this ) )
      {
         suppressed = 1;
         if( definitionRecord->gatedByArming && ( !armed || suppressed
             || ( definitionRecord->gatedByOwnerRange && !ownerRangeLatch ) ) )
            markProjectileArmedAndClearFuse();
      }
   }
   return true;
}

//@WRITTEN 0x0044a888 Projectile::checkProjectilePassedTarget
bool Projectile::checkProjectilePassedTarget( float dt )
{
   // The script column is retained as a typed member; one flag gates the caller,
   // while another is the helper's independent guidance-only route.
   if( targetNotifyRegistered )
   {
      if( definitionRecord->passedTargetKind != 0 )
      {
         Point3F delta = cachedTargetPosition;
         delta -= getTransform().p;
         const Point3F &velocity = getLinearVelocity();
         if( m_asm_dot3( &velocity, &delta ) < -1.0f )
         {
            if( wasApproaching && !expiryValidity() )
               return false;
         }
         else
            wasApproaching = 1;
      }

      if( targetLeads )
      {
         // Original does not test targetObject for null here.
         SimMovement *target = static_cast<SimMovement *>( targetObject );
         m_mul( targetQueryPoint, target->transform, &cachedTargetPosition );
         cachedTargetVelocity = target->getLinearVelocity();
      }
   }

   if( targetNotifyRegistered || definitionRecord->cruises )
   {
      guidanceStep( dt );
      return true;
   }
   return false;
}

//@WRITTEN 0x0044a9b8 Projectile::thrustStep
bool Projectile::thrustStep( float dt )
{
   // Reads the row-1 forward axis and the definition's values and updates the velocity delta,
   // the velocity and the terminal latch; the axis local is reused for the scaled increment.
   Point3F axis;
   getTransform().getRow( 1, &axis );
   if( m_dot( axis, getLinearVelocity() ) > definitionRecord->maxSpeed )
   {
      terminalVelocityLatch = 1;
      return false;
   }

   const float accelerationDt = definitionRecord->acceleration * dt;
   axis *= SS_PROJ_THRUST_HALF_STEP * accelerationDt;
   velocityDelta += axis;
   axis += getLinearVelocity();
   setLinearVelocity( axis );
   return true;
}

//@WRITTEN 0x0044aa94 Projectile::checkProjectileRangeExpired
bool Projectile::checkProjectileRangeExpired( Point3F &proposedPosition )
{
   // The terrain ray's hit height.  The helper may latch the passed-target flag, refresh clearance, refuse
   // an opaque row, stop velocity and clamp proposed z.
   groundHeight = updateGroundProbe( &groundNormal );
   // A NaN takes the still-flying arm; strict `>` does the same.
   if( groundHeight + 0.5f > proposedPosition.z && !ownerRangeLatch
       && definitionRecord->gatedByOwnerRange && !shouldProjectileCollide( 2 ) )
   {
      ownerRangeLatch = 1;
      refreshGroundClearance();
      forceMask &= ~SimMovementGravityForce;

      if( fireTimerGateOpen() && !armWeaponFireTimers() )
         return false;

      const Point3F zeroVelocity( 0.0f, 0.0f, 0.0f );
      setLinearVelocity( zeroVelocity );
      proposedPosition.z = groundHeight + groundClearance;
   }

   if( clearanceFresh && !fuseLit )
   {
      if( fireTimerGateOpen() )
         checkProximityFuseTriggered( proposedPosition );
   }
   return true;
}

//@WRITTEN 0x0044ac10 Projectile::onDeleteNotify
void Projectile::onDeleteNotify( SimObject *object )
{
   // The callback's object pointer is compared directly with the target.
   // It does not chain, and an unrelated pointer leaves both projectile fields untouched.
   if( object != targetObject )
      return;
   targetObject = 0;
   targetNotifyRegistered = 0;
   setMaskBits( NetMaskTargetLost );
}

//@WRITTEN 0x0044ac34 Projectile::setTargetObject
void Projectile::setTargetObject( SimObject *target, Int32 mode )
{
   // The order is material: the tracking gate and optional aim-point query precede
   // setMaskBits/clearNotify; clearNotify precedes the NULL/unbind return; target storage and
   // deleteNotify precede the two type-specific cache arms.  The two queries are expanded in
   // place (two stack records), not called out of line.
   if( !definitionRecord->isGuided && !tracking )
      return;

   if( tracking && target )
   {
      SSMountNodeQuery query;
      query.type = SS_QUERY_MOUNT_NODE;
      if( target->processQuery( reinterpret_cast<SimQuery *>( &query ) ) )
         m_mul( query.nodePosition,
                query.tmat, &aimPoint );
      else
      {
         // The original false-query arm reads the target's position directly. Its use is grounded as the
         // position prefix of the SimMovement target family; no null/unsupported-target fallback
         // is inserted here.
         aimPoint = static_cast<SimMovement *>( target )->getTransform().p;
      }
   }

   if( getManager() )
      setMaskBits( NetMaskTargetChanged );

   if( targetNotifyRegistered )
      clearNotify( targetObject );

   if( !target )
   {
      targetNotifyRegistered = 0;
      targetObject = 0;
      return;
   }

   targetObject = target;
   if( getManager() )
      deleteNotify( targetObject );
   targetBindingArgument = mode;
   targetNotifyRegistered = 1;

   if( targetObject->getType() & SimVehicleObjectType )
   {
      Vehicle *vehicle = static_cast<Vehicle *>( targetObject );
      targetLeads = 1;
      cachedTargetVelocity = vehicle->getLinearVelocity();
      vehicle->getRegionPoint( targetBindingArgument, &targetQueryPoint );
      m_mul( targetQueryPoint, vehicle->getTransform(),
             &cachedTargetPosition );
   }
   else
   {
      SSMountNodeQuery query;
      targetLeads = 0;
      cachedTargetVelocity.set( 0.0f, 0.0f, 0.0f );
      query.type = SS_QUERY_MOUNT_NODE;
      if( targetObject->processQuery( reinterpret_cast<SimQuery *>( &query ) ) )
         m_Point3F_TMat3F_mul( &query.nodePosition,
                               &query.tmat, &cachedTargetPosition );
      else
         cachedTargetPosition.set( 0.0f, 0.0f, 0.0f );
   }
}

//@WRITTEN 0x0044ae18 Projectile::guidanceStep
void Projectile::guidanceStep( float dt )
{
   const TMat3F &before = getTransform();
   const Point3F &velocity = getLinearVelocity();
   Point3F row0, row1, row2;
   before.getRow( 0, &row0 );
   before.getRow( 1, &row1 );
   before.getRow( 2, &row2 );
   const float speed = m_Point3F_len( &velocity );
   Point3F aim;
   if( targetNotifyRegistered )
   {
      aim = cachedTargetPosition;
      aim -= before.p;
      Point3F relativeVelocity = velocity;
      if( speed < definitionRecord->maxSpeed )
      {
         const float scale = ( 0.5f * definitionRecord->acceleration + speed )
                           / ( SS_GUIDE_LEAD_BIAS + speed );
         relativeVelocity.x *= scale;
         relativeVelocity.y *= scale;
         relativeVelocity.z *= scale;
      }
      // Lead the target: the dot of the relative velocity with itself is spilled by the compiler
      // across the second dot, and the quotient reuses the same local.
      float leadTime = m_dot( relativeVelocity, relativeVelocity )
                     - m_dot( cachedTargetVelocity, relativeVelocity );
      if( !IsEqual( leadTime, 0.0f ) )
      {
         leadTime = m_dot( aim, relativeVelocity ) / leadTime;
         if( leadTime > 0.0f )
         {
            aim.x += leadTime * cachedTargetVelocity.x;
            aim.y += leadTime * cachedTargetVelocity.y;
            aim.z += leadTime * cachedTargetVelocity.z;
         }
      }
   }
   else
      aim = velocity;

   if( clearanceFresh && !fuseLit )
   {
      if( definitionRecord->followsTerrain )
      {
         Point3F projectedNormal = groundNormal;
         projectedNormal *= m_dot( groundNormal, aim );
         aim -= projectedNormal;
         const float drop = groundHeight + groundClearance - before.p.z;
         aim.z += m_Point3F_lenf( &aim ) * ( SS_GUIDE_HALF_STEP * drop );
         if( -( SS_GUIDE_CLEARANCE_MULT * groundClearance ) > drop
             && definitionRecord->gatedByOwnerRange )
         {
            ownerRangeLatch = 0;
            terminalVelocityLatch = 0;
            markProjectileArmedAndClearFuse();
         }
      }
      else
         aim.z = groundClearance;
   }

   const float side = m_asm_dot3( &row0, &aim );
   const float forward = (float)fabs( (double)m_asm_dot3( &row1, &aim ) );
   const float up = m_asm_dot3( &row2, &aim );
   float yaw, pitch;
   if( forward > SS_GUIDE_TURN_GATE )
   {
      yaw = SS_GUIDE_YAW_GAIN * side / forward;
      if( yaw < -1.0f )
         yaw = -1.0f;
      if( yaw > 1.0f )
         yaw = 1.0f;
      pitch = SS_GUIDE_PITCH_GAIN * up / forward;
      if( pitch < -1.0f )
         pitch = -1.0f;
      if( pitch > 1.0f )
         pitch = 1.0f;
   }
   else
   {
      yaw = 0.0f;
      pitch = 0.0f;
   }

   const float turnRate = turnRateSelector ? definitionRecord->turnJitter
                                           : definitionRecord->turnRate;
   yaw = turnRate * dt * yaw;
   pitch = turnRate * dt * pitch;

   RMat3F deltaRotation;
   EulerF( pitch, 0.0f, yaw ).makeMatrix( &deltaRotation );
   TMat3F next;
   m_mul( deltaRotation, before, &next );

   // Roll correction (a definition field): when the new forward axis is not nearly parallel to the
   // ground normal, rebuild the basis from cross products. rollCorrectionSide records which arm ran.
   if( definitionRecord->rollCorrection )
   {
      next.getRow( 1, &row1 );
      if( (float)fabs( (double)m_dot( row1, groundNormal ) ) < SS_GUIDE_ROLL_GATE )
      {
         if( m_dot( row1, aim ) < 0.0f )
         {
            m_cross( row1, groundNormal, &row0 );
            row0.normalize();
            m_cross( groundNormal, row0, &row1 );
            next.setRow( 0, row0 );
            next.setRow( 1, row1 );
            next.setRow( 2, groundNormal );
            rollCorrectionSide = 1;
         }
         else
         {
            next.getRow( 0, &row0 );
            row0.z = 0.0f;
            m_cross( row0, row1, &row2 );
            row2.normalize();
            m_cross( row1, row2, &row0 );
            next.setRow( 0, row0 );
            next.setRow( 1, row1 );
            next.setRow( 2, row2 );
            rollCorrectionSide = 0;
         }
      }
   }

   setPosition( next, true );

   Point3F delta;
   next.getRow( 1, &delta );
   delta *= speed;
   delta -= velocity;
   delta *= SS_GUIDE_HALF_STEP;
   velocityDelta += delta;
   delta += velocity;
   setLinearVelocity( delta );
}

//@WRITTEN 0x0044b6d0 Projectile::emitSmokePuff
void Projectile::emitSmokePuff()
{
   // Selects the interval before testing the global gate. The data scalar is kept
   // separate in the expression because the original uses it both as a gate and as a term.
   const float interval = fastTrail ? 0.05f : 0.5f;
   if( !( ssFxSmokeDustDetail > 0.0f ) )
      return;

   if( interval + 1.0f - ssFxSmokeDustDetail + smokeStamp
       >= getManager()->getCurrentTime() )
      return;

   SmokePuff *puff = new SmokePuff( getLinearPosition(), Point3F( 0.0f, 0.0f, 0.0f ) );

   // The original null path still calls the manager's addObject entry with nullptr.
   getManager()->addObject( puff );
   smokeStamp = getManager()->getCurrentTime();
}

//@WRITTEN 0x0044b790 Projectile::armWeaponFireTimers
bool Projectile::armWeaponFireTimers()
{
   if( definitionRecord->terrainCrossing )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
         forwardCurrentTransformIfActive( 0 );
      return false;
   }

   // The one-time stamps are gated by a flag; the later tests run on every call.
   if( !fireTimerState )
   {
      const float now = getManager()->getCurrentTime();
      rateTimeoutAt = now + definitionRecord->rateTimeout;
      burnIntervalAt = now + definitionRecord->burnInterval;
      fireTimerState = 1;
   }

   if( isAccelerating() )
      forceMask &= ~SimMovementGravityForce;
   if( definitionRecord->cruises && !clearanceFresh )
      refreshGroundClearance();
   return true;
}

void Projectile::markProjectileArmedAndClearFuse()
{
   // A definition flag gates the force bit; a second flag is cleared unconditionally.
   if( definitionRecord->appliesForce )
      forceMask |= SimMovementGravityForce;
   clearanceFresh = 0;
}

//@WRITTEN 0x0044b878 Projectile::refreshGroundClearance
void Projectile::refreshGroundClearance()
{
   const TMat3F &xf = getTransform();
   if( definitionRecord->followsTerrain )
   {
      groundClearance = pickGreater( 0.5f, xf.p.z - groundHeight );
   }
   else
      groundClearance = xf.p.z;
   clearanceFresh = 1;
}

//@WRITTEN 0x0044b8d8 Projectile::checkProximityFuseTriggered
void Projectile::checkProximityFuseTriggered( const Point3F &position )
{
   // A proximity hit lights the fuse and returns; anything else, including a non-positive
   // radius, falls into the steep-flight arm unless a definition flag suppresses it.
   if( definitionRecord->proximityFuseRadius > 0.0f )
   {
      Point3F delta = cachedTargetPosition;
      delta -= position;
      if( delta.lenf() <= definitionRecord->proximityFuseRadius )
      {
         fuseLit = 1;
         return;
      }
   }
   if( definitionRecord->followsTerrain == 0 )
   {
      const Point3F &velocity = getLinearVelocity();
      if( velocity.z * velocity.z > ( velocity.x * velocity.x + velocity.y * velocity.y ) * 0.0625f )
         fuseLit = 1;
   }
}


// True when the vector's squared length is under 16.
//@WRITTEN 0x0044b998 Projectile::isWithinFourUnits
bool Projectile::isWithinFourUnits( const Point3F *vector )
{
   return m_dot( *vector, *vector ) < 16.0f;
}

//@WRITTEN 0x0044b9c4 Projectile::updateGroundProbe
float Projectile::updateGroundProbe( Point3F *normalOut )
{
   // The first query is the terrain's getSurfaceInfo at the projectile's x/y.
   // The return and normal start as -2000 and +Z. A successful terrain surface replaces them.
   // The probe point lives in the frame as a Point3F whose x/y double as the Point2F argument.
   Point3F probe = getTransform().p;
   float groundZ = -2000.0f;                       // ds:0x44bb70
   normalOut->set( 0.0f, 0.0f, 1.0f );
   probe.z = 3.0f + probe.z;                       // ds:0x44bb6c

   // Only null-checks the manager's pointer; unlike the other lookup it does not RTTI-cast.
   SimTerrain *terrain = static_cast<SimTerrain *>( getManager()->findObject( 8 ) );
   if( terrain )
   {
      CollisionSurface terrainSurface;
      if( terrain->getSurfaceInfo( *reinterpret_cast<const Point2F *>( &probe ), &terrainSurface ) )
      {
         groundZ = terrainSurface.position.z;
         *normalOut = terrainSurface.normal;
      }
   }

   const bool probeAboveTerrain = probe.z < groundZ;
   SimContainer *root = static_cast<SimContainer *>( getManager()->findObject( 7 ) );

   // Match the original stack record field by field. Its id and detail words are not written.
   SimContainerQuery query;
   query.type = -1;
   query.mask = 0x2000;
   query.box.fMin = probe;
   query.box.fMax = probe;
   if( probeAboveTerrain )
   {
      // The original writes (0,0,2000) to a temporary and subtracts it from the probe point;
      // preserve its resulting endpoint, including the negative x/y coordinates.
      Point3F down( 0.0f, 0.0f, 2000.0f );
      query.box.fMax -= down;
   }
   else
      query.box.fMax.z = groundZ;

   SimCollisionInfo info;
   if( root->findLOS( query, &info, (SimCollisionImageQuery::Detail) 2 ) )
   {
      info.surfaces[ 0 ].transform( info.surfaces.tWorld );
      groundZ = info.surfaces[ 0 ].position.z;
      *normalOut = info.surfaces[ 0 ].normal;
   }
   return groundZ;
}

// One body for the server and the ghost: the manager is compared with getManager(1) at each of its four forks.
// Called from processEvent's timer arm.  Callees in order: latchChargeReachedFlag, checkProjectilePassedTarget,
// the thrust virtual, setTimeSlice, setTargetObject, updateMovement, checkProjectileRangeExpired,
// the smoke virtual, shouldProjectileCollide, sweep, impact, terrain,
// forwardTransformUpdate, isPositionObstructed, setPosition.
//@WRITTEN 0x0044bb70 Projectile::updateProjectileMotion
void Projectile::updateProjectileMotion( float )
{
   if( impactEventPosted )
      return;

   float now = getManager()->getCurrentTime();
   float dt = now - spawnTime;
   if( dt < 0.0001 )
      return;
   spawnTime = now;

   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() && !( now < expiryTime ) )
   {
      if( definitionRecord->survivesExpiry )
         forwardCurrentTransformIfActive( 0 );
      else
         deleteObject();
      return;
   }

   velocityDelta.set( 0.0f, 0.0f, 0.0f );
   Point3F start = getTransform().p;
   TMat3F next;
   bool underPower = false;

   if( definitionRecord->gatedByArming && !latchChargeReachedFlag( now ) )
      return;

   if( projectileGateOpen( this ) && definitionRecord->isGuided && checkProjectilePassedTarget( dt ) )
      underPower = true;

   if( projectileGateOpen( this ) && projectileHasThrust( definitionRecord )
       && !terminalVelocityLatch && !rollCorrectionSide && thrustStep( dt ) )
      underPower = true;
   setTimeSlice( dt );

   if( tracking )
   {
      if( spawnImpactSource && spawnImpactSource->trackedTarget != targetObject )
      {
         setTargetObject( 0, 0 );
         setMaskBits( NetMaskTargetChanged );
         tracking = 0;
         setLinearVelocity( Point3F( getLinearVelocity().x * 0.8f, getLinearVelocity().y * 0.8f,
                                     getLinearVelocity().z ) );
      }
      else if( targetObject && !terminalTurnLatch )
      {
         float toTargetLength = m_distf( static_cast<SimMovement *>( targetObject )->getTransform().p,
                                         getTransform().p );
         if( toTargetLength <= artilleryRange )
         {
            if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
            {
               Point3F aim = aimPoint;
               aim -= getTransform().p;
               float aimLength = m_Point3F_len( &aim );
               float inverseLength = 1.0f / aimLength;
               aim.x *= inverseLength;
               aim.y *= inverseLength;
               aim.z *= inverseLength;
               float speed = m_Point3F_len( &getLinearVelocity() );
               aim.x *= speed;
               aim.y *= speed;
               aim.z *= speed;
               setLinearVelocity( aim );
            }
            forceMask &= ~SimMovementGravityForce;
            terminalTurnLatch = 1;
         }
      }
   }

   updateMovement( &next );
   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() && correctionDuration > 0.0f )
   {
      const float correctionStep = correctionDuration > dt ? dt : correctionDuration;
      correctionDuration -= dt;
      Point3F correction = correctionVelocity;
      correction *= correctionStep;
      next.p -= correction;
   }

   if( definitionRecord->cruises && !checkProjectileRangeExpired( next.p ) )
      return;

   if( underPower )
   {
      Point3F velocity = getLinearVelocity();
      velocity += velocityDelta;
      setLinearVelocity( velocity );
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
   {
      if( definitionRecord->animatesShape && renderedThisFrame )
      {
         TSShapeInstance::Thread *thread = renderImage.shape->getThread( 0 );
         thread->AdvanceTime( dt );
      }
      if( definitionRecord->emitsSmoke && projectileGateOpen( this ) )
         emitSmokePuff();
   }

   Point3F step = start;
   step -= next.p;
   if( m_asm_dot3( &step, &step ) > 0.1f || shouldProjectileCollide( ssProjectileCollisionMask ) )
   {
      SimCollisionInfo info;
      if( sweepProjectileSegment( start, next.p, &info ) )
      {
         setPosition( next, true );
         handleObjectImpact( &info, 1 );
         return;
      }

      if( gProjectileSweepMask & 2 )
      {
         CollisionSurface terrainSurface;
         if( checkTerrainSurfaceCrossing( start, next.p, &terrainSurface ) )
         {
            forwardTransformUpdate( terrainSurface.normal, terrainSurface.position,
                                    &definitionRecord->terrainImpactEffect, 0, 0 );
            if( tracking && spawnImpactSource )
            {
               SimMessageEvent event;
               event.message = 0x11;
               spawnImpactSource->processEvent( &event );
            }
            return;
         }
      }
   }

   if( definitionRecord->proximityRadius > 0.0f && projectileGateOpen( this )
       && isPositionObstructed( next.p ) )
   {
      setPosition( next, true );
      forwardCurrentTransformIfActive( 0 );
      return;
   }
   setPosition( next, true );
}

//@WRITTEN 0x0044c488 Projectile::checkTerrainSurfaceCrossing
bool Projectile::checkTerrainSurfaceCrossing(
   const Point3F &start, Point3F &end, CollisionSurface *surface )
{
   // The edge latch byte: clear terrain/above-ground sets it,
   // a confirmed grid contact clears it, and only the two resolve paths set it again.
   SimTerrain *terrain = dynamic_cast<SimTerrain *>( getManager()->findObject( 8 ) );
   if( !terrain )
      return false;

   // Original passes &end itself as the Point2F (x, y are its first two floats).
   if( terrain->getSurfaceInfo( *reinterpret_cast<const Point2F *>( &end ), surface )
       && !( surface->position.z < end.z ) )
   {
      if( terrainClear )
      {
         // The original constructs GridCollision from the terrain's grid resource and a copied TMat3F
         // inverse transform. In this tree those are the typed GridFile resource and inverse transform.
         GridFile *gridFile = terrain->getGridFile();
         TMat3F invTransform = terrain->getInvTransform();
         GridCollision grid( gridFile, &invTransform );
         // The call pushes 1 then 0; stack source order is
         // (LOS=true, collideWithHoles=false) under Borland's left-to-right pushes.
         if( !grid.collide( start, end, true, false ) )
         {
            terrainClear = 0;
            return false;
         }
      }
      else
         return false;

      terrainClear = 0;
      // The terrain branch passes reason mask 2 to shouldProjectileCollide.
      if( shouldProjectileCollide( 2 ) )
      {
         reflectVelocityOffSurface( surface->normal, surface->position );
         end.z = surface->position.z + 0.5f;
         terrainClear = 1;
      }
      else if( !definitionRecord->terrainCrossing )
      {
         // Ray-plane intersection: t = dot(n, start - planePoint) / dot(n, start - end),
         // hit = start + t * (end - start).  Each vector is a copy then an in-place -=.
         Point3F hit = start;
         Point3F scaled = end;
         scaled -= start;
         Point3F planeDelta = start;
         planeDelta -= Point3F( end.x, end.y, surface->position.z );
         Point3F segmentDirection = start;
         segmentDirection -= end;
         scaled *= m_dot( surface->normal, planeDelta )
                   / m_dot( surface->normal, segmentDirection );
         hit += scaled;
         surface->position = hit;
         return true;
      }
      else
      {
         const Point3F zeroVelocity( 0.0f, 0.0f, 0.0f );
         setLinearVelocity( zeroVelocity );
         forceMask &= ~SimMovementGravityForce;
         end.z = surface->position.z + 0.5f;
         terrainClear = 1;
      }
   }
   else
      terrainClear = 1;
   return false;
}

//@WRITTEN 0x0044c844 Projectile::sweepProjectileSegment
bool Projectile::sweepProjectileSegment(
   const Point3F &start, Point3F &end, SimCollisionInfo *info )
{
   // The query selects one of the two measured masks, then removes the terrain bit.
   // It leaves query type and detail unwritten. The findLOS detail is the
   // explicit third argument, 3 (High), not query.detail.
   SimContainerQuery query;
   SimObject *hit;
   query.box.fMin = start;
   query.box.fMax = end;
   if( leftOwner )
      query.id = -1;
   else
      query.id = ownerObjectId;
   if( definitionRecord->setsTargetTypeBit )
      query.mask = gProjectileSweepMaskGround & ~2;
   else
      query.mask = gProjectileSweepMask & ~2;

   SimContainer *root = 0;
   root = findObject( getManager(), SimRootContainerId, root );
   if( root->findLOS( query, info, SimCollisionImageQuery::High ) )
   {
      // The original routine reads the hit's type without a null test.
      hit = info->object;
      if( shouldProjectileCollide( hit->getType() ) && !( targetNotifyRegistered && hit == targetObject ) )
      {
         info->surfaces[ 0 ].transform( info->surfaces.tWorld );
         reflectVelocityOffSurface( info->surfaces[ 0 ].normal, info->surfaces[ 0 ].position );
         end = info->surfaces[ 0 ].position;
         Point3F bounceDirection = getLinearVelocity();
         m_Point3F_normalizef( &bounceDirection );
         bounceDirection *= 0.5f;
         end += bounceDirection;
      }
      else
         return true;
   }
   return false;
}

//@WRITTEN 0x0044c9dc Projectile::isPositionObstructed
bool Projectile::isPositionObstructed( const Point3F &position )
{
   // Broad phase: the query's id is the owner until the release flag is set; the
   // detail word and record tail are not written. The mask data word is 0x00000200;
   // its sole live reader is this one.
   SimContainer *root = static_cast<SimContainer *>( getManager()->findObject( 7 ) );
   SimContainerQuery query;
   SimContainerList candidates;
   if( leftOwner )
      query.id = -1;
   else
      query.id = ownerObjectId;
   query.type = (UInt32)-1;
   query.mask = gProjectileObstructionMask;
   query.box.fMin = query.box.fMax = position;
   query.box.fMin -= definitionRecord->proximityRadius;
   query.box.fMax += definitionRecord->proximityRadius;
   root->findIntersections( query, &candidates );
   if( candidates.empty() )
      return false;

   // The original routine builds one function-local sphere image (0x736540) on first use.
   static SimCollisionSphereImage sphere;
   sphere.radius = definitionRecord->proximityRadius;
   sphere.center = position;
   sphere.transform.identity();

   CollisionSurfaceList surfaces;
   SimCollisionImageQuery imageQuery;
   for( Int32 ci = 0; ci < candidates.size(); ci++ )
   {
      imageQuery.detail = SimCollisionImageQuery::High;
      if( !candidates[ ci ]->processQuery( &imageQuery ) )
         continue;

      for( Int32 ii = 0; ii < imageQuery.count; ii++ )
      {
         surfaces.clear();
         if( SimCollisionImage::test( &sphere, imageQuery.image[ ii ], &surfaces ) )
            return true;
      }
   }
   return false;
}

// The world mask word is the global read here.
//@WRITTEN 0x0044cc78 Projectile::shouldProjectileCollide
bool Projectile::shouldProjectileCollide( UInt32 worldMask )
{
   return definitionRecord->canCollide
      && !projectileGateOpen( this )
      && !isWithinFourUnits( &getLinearVelocity() )
      && ( ssProjectileCollisionMask & worldMask ) != 0;
}

//@WRITTEN 0x0044cd00 Projectile::reflectVelocityOffSurface
void Projectile::reflectVelocityOffSurface( const Point3F &normal, const Point3F &position )
{
   // The position argument arrives in a register and is never read.
   Point3F velocity = getLinearVelocity();
   Point3F scaledNormal = normal;
   scaledNormal *= m_dot( normal, velocity ) * 2.0f;
   velocity -= scaledNormal;
   velocity *= 0.25f;
   setLinearVelocity( velocity );
   leftOwner = 1;
}


//@WRITTEN 0x0044cde4 Projectile::leaveRenderSet
void Projectile::leaveRenderSet()
{
   removeFromSet( 0xc );
   alternateArm = 1;
}

//@WRITTEN 0x0044cdfc Projectile::forwardTransformUpdate
void Projectile::forwardTransformUpdate( const Point3F &axis,
                                                              const Point3F &position,
                                                              const Int32 *effectId,
                                                              SimObjectId ownerId,
                                                              bool wantDebris )
{
   // The source arguments are (effectId*, ownerId, wantDebris), pushed in that order by
   // its caller.  The virtual has its own source order (ownerId, effectId*, wantDebris),
   // independently confirmed by the direct call.
   if( impactEffectHandedOff )
      return;

   impactEffectHandedOff = 1;
   spawnImpactEffect( axis, position, ownerId, effectId, wantDebris ); // virtual, both sides

   if( getManager() == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      if( definitionRecord->blastRadius > 0.0f )
         postBlastDamageEvent( &position );
      postProjectileImpactEvent();
   }
   else
      leaveRenderSet();

   if( previewFlag )
      bindPreviewControlObject();
}



//@WRITTEN 0x0044ce98 Projectile::forwardCurrentTransformIfActive
void Projectile::forwardCurrentTransformIfActive( bool wantDebris )
{
   // Checks the flag before it copies row 1 and calls the effect helper with the definition's effect id and
   // owner id zero.  The position is the transform's p.
   if( impactEffectHandedOff )
      return;
   Point3F axis;
   getTransform().getRow( 1, &axis );
   forwardTransformUpdate( axis, getTransform().p, &definitionRecord->impactEffect, 0, wantDebris );
}

//@WRITTEN 0x0044cee4 Projectile::handleObjectImpact
void Projectile::handleObjectImpact( SimCollisionInfo *info, bool wantDebris )
{
   // The server's point blast is posted before the surface is transformed; the
   // impact virtual and its subsequent handoff receive the transformed world point and normal.
   if( impactEffectHandedOff )
      return;

   if( getManager() == SimGame::get()->getManager( SimGame::SERVER )
       && !( definitionRecord->blastRadius > 0.0f ) )
      postBlastEventForImpact( info );

   info->surfaces[0].transform( info->surfaces.tWorld );

   // Original reads the hit object's position without a null check. Preserve that access order.
   Int32 effectId = definitionRecord->impactEffect;
   if( info->object->getType() & SS_HIT_OBJECT_IS_VEHICLE )
   {
      // Adds to the hit object rather than loading: this is the in-place shield record.
      if( ( &static_cast<Vehicle *>( info->object )->shieldRecord )->fraction() > 0.4f )
      {
         effectId = definitionRecord->shieldImpactEffect;
         wantDebris = 0;
      }
   }

   const SimObjectId hitId = info->object ? info->object->getId() : 0;
   forwardTransformUpdate( info->surfaces[0].normal, info->surfaces[0].position, &effectId, hitId, wantDebris );
}

//@WRITTEN 0x0044cfc8 Projectile::postBlastDamageEvent
void Projectile::postBlastDamageEvent( const Point3F *position )
{
   // The area blast: the event is a stack local that never posts; applyBlastInRadius
   // hands it to each candidate. The momentum vector stays zero, the impulse goes in as a scale.
   SimDamageEvent event;
   event.origin = ownerObjectId;
   event.damageType = SimDamageEvent::General;
   event.projectileId = definitionId;
   event.damageValue = definitionRecord->damage * damageScale;
   Point3F centre = *position;
   Point3F step = getLinearVelocity();
   const float lengthSq = m_dot( getLinearVelocity(), getLinearVelocity() );
   if( lengthSq > 0.1f )
   {
      step *= 0.25f / m_sqrt( lengthSq );
      centre -= step;
   }
   // Raw signature (ssDeathPredicate.h): centre, direction and mask are passed first,
   // then radius, impulse, event, excluded id and manager.
   applyBlastInRadius( &centre, getLinearVelocity(), gProjectileBlastMask,
                       definitionRecord->blastRadius, definitionRecord->impulse,
                       &event, getId(), getManager() );
}

//@WRITTEN 0x0044d154 applyBlastInRadius
void applyBlastInRadius( const Point3F *centre, const Point3F &baseDir, UInt32 mask,
                         float radius, float impulseScale, SimDamageEvent *ev,
                         SimObjectId excludeId, SimManager *manager )
{
   // Broad phase over the root container, then the per-object delivery.
   SimContainer *root = static_cast<SimContainer *>( manager->findObject( 7 ) );
   SimContainerQuery query;
   SimContainerList candidates;
   query.id = excludeId;
   query.type = (UInt32)-1;
   query.mask = mask;
   query.box.fMin = query.box.fMax = *centre;
   query.box.fMin -= radius;
   query.box.fMax += radius;
   root->findIntersections( query, &candidates );
   if( candidates.empty() )
      return;
   deliverBlastToObjects( centre, &baseDir, ev, radius, impulseScale, &candidates, manager );
}

//@WRITTEN 0x0044d254 deliverBlastToObjects
void deliverBlastToObjects( const Point3F *centre, const Point3F *baseDir, SimDamageEvent *ev,
                            float radius, float impulseScale, SimContainerList *candidates,
                            SimManager *manager )
{
   // The damage value is read once because the per-delivery falloff overwrites it.
   const float fullDamage = ev->damageValue;

   static SimCollisionSphereImage sphere;
   sphere.radius = radius;
   sphere.center = *centre;
   sphere.transform.identity();

   CollisionSurfaceList surfaces;
   SimCollisionInfo info;
   ev->collisionInfo = &info;
   SimObject *owner = manager->findObject( ev->origin );
   ev->collisionInfo->object = owner;
   ev->team = 0;
   if( owner )
   {
      if( owner->getType() & SS_BLAST_OWNER_HAS_TEAM_MASK )
         ev->team = static_cast<Vehicle *>( owner )->team;
      if( owner->getType() & SS_BLAST_OWNER_HAS_TEAM_BYTE )
         ev->team = static_cast<StaticShape *>( owner )->teamMask;
   }

   for( Int32 ci = 0; candidates->size() > ci; ci++ )
   {
      SimCollisionImageQuery query;
      query.detail = SimCollisionImageQuery::High;
      if( !(*candidates)[ ci ]->processQuery( &query ) )
         continue;

      bool first = true;
      bool latched = false;
      for( Int32 ii = 0; ii < query.count; ii++ )
      {
         surfaces.clear();
         if( !SimCollisionImage::test( &sphere, query.image[ ii ], &surfaces ) )
            continue;

         ev->collisionInfo->surfaces.tWorld = surfaces.tWorld;
         ev->collisionInfo->surfaces.tLocal = surfaces.tLocal;

         Int32 i = 0;
         while( i < surfaces.size() )
         {
            float best = radius * radius;
            Int32 bestIndex;
            bool found = false;
            bool inside = false;
            Int32 prev = i;
            while( i < surfaces.size() )
            {
               if( surfaces[ i ].part != surfaces[ prev ].part )
                  break;
               prev = i;
               i++;
               if( inside )
                  continue;
               Point3F delta;
               const CollisionSurface &surf = surfaces[ prev ];
               m_Point3F_TMat3F_mul( &surf.position, &surfaces.tWorld, &delta );
               delta -= *centre;
               const float distSq = delta.lenSq();
               if( !( distSq < best ) )
                  continue;
               found = true;
               bestIndex = prev;
               if( distSq < 1.0f )
               {
                  inside = true;
                  best = 1.0f;
                  // This is m_Point3F_RMat3F_mul: the normal is rotated, not translated.
                  m_mul( surfaces[ prev ].normal, static_cast<const RMat3F &>( surfaces.tWorld ), &ev->mv );
                  ev->mv.neg();
               }
               else
               {
                  best = distSq;
                  ev->mv = delta;
               }
            }
            if( !found )
               continue;

            ev->collisionInfo->object = (*candidates)[ ci ];
            ev->collisionInfo->image = query.image[ ii ];
            ev->collisionInfo->imageIndex = ii;
            const float dist = m_sqrt( best );
            if( first )
            {
               ev->mv *= 1.0f / dist;
               ev->mv *= 1.01f - dist / radius;
               ev->mv *= 50.0f;
               if( inside )
                  ev->mv += *baseDir;
               ev->mv *= impulseScale;
            }
            else if( inside && !latched )
            {
               ev->mv = *baseDir;
               ev->mv *= impulseScale;
            }
            else
               ev->mv.set( 0.1f, 0.0f, 0.0f );
            if( inside )
               latched = true;
            float falloff = 1.0f - ( dist - 1.0f ) / radius;
            falloff *= falloff;
            ev->damageValue = falloff * fullDamage;
            ev->collisionInfo->surfaces.clear();
            ev->collisionInfo->surfaces.push_back( surfaces[ bestIndex ] );
            (*candidates)[ ci ]->processEvent( ev );
            first = false;
         }
      }
   }
}

//@WRITTEN 0x0044d870 Projectile::postBlastEventForImpact
void Projectile::postBlastEventForImpact( SimCollisionInfo *info )
{
   // The point-blast damage event, built on the stack and handed to the victim.
   SimDamageEvent event;
   event.damageType = SimDamageEvent::General;
   event.projectileId = definitionId;
   event.damageValue = definitionRecord->damage * damageScale;
   event.collisionInfo = info;
   event.origin = ownerObjectId;
   event.mv = getLinearVelocity();
   event.mv *= definitionRecord->impulse;
   SimObject *origin = getManager()->findObject( ownerObjectId );
   event.team = 0;
   if( origin )
   {
      if( origin->getType() & SS_BLAST_OWNER_HAS_TEAM_MASK )
         event.team = static_cast<Vehicle *>( origin )->team;
      if( origin->getType() & SS_BLAST_OWNER_HAS_TEAM_BYTE )
         event.team = static_cast<StaticShape *>( origin )->teamMask;
   }
   info->object->processEvent( &event );
}

// `point` is a pointer whose address the original takes and drops after the offset: it is homed at entry and
// reloaded for each component.  A `const Point3F &` parameter cannot be marked so (reference/BCC32-ALLOCATOR.md, "Every address node");
// which statement the studio had is not known (maintainer's ruling, 2026-12-09).
//@WRITTEN 0x0044d9ac projectilePointVisibleToLocalView
bool projectilePointVisibleToLocalView(SimManager *manager,
                                               const Point3F *point,
                                               SimObjectId ownerId)
{
   PlayerPacketStreamClient *psc = static_cast<PlayerPacketStreamClient *>(manager->findObject(PlayerPSCId));
   Vehicle *view = psc->ssGetControlObject();
   if (!view || !view->hudAttached)
      return true;

   const float &detail = SimExplosionCloud::detailScale;
   if (ownerId == view->getId() && detail < 0.75f)
      return false;

   Point3F forward;
   view->getForwardVector(&forward); // virtual
   const Point3F &viewPos = view->getTransform().p;
   Point3F offset = *point - viewPos;
   &point;                  // see above: the address taken, nothing else
   // The original dot returns in ST0 and is compared without a binary32 spill.
   if (m_asm_dot3(&forward, &offset) < 0.0f)
      return false;

   const float range = detail * 800.0f + (1.0f - detail) * 200.0f;
   return m_asm_dot3(&offset, &offset) < range * range;
}

//@WRITTEN 0x0044dac8 Projectile::spawnImpactEffect
void Projectile::spawnImpactEffect(const Point3F &axis,
 const Point3F &position,SimObjectId ownerId,const Int32 *effectId,bool wantDebris)
{
   const bool show = !( *effectId > 0
      && SimGame::get()->getManager(SimGame::SERVER) != getManager() && !tracking
      && !projectilePointVisibleToLocalView(getManager(),&position,ownerId) );
   if (*effectId > 0 && show) {
      SimManager *server = SimGame::get()->getManager(SimGame::SERVER);
      if (server == getManager()) {
         impactEffectRecorded = 1;
         impactPosition = position;
         impactAxis = axis;
         impactEffectId = *effectId;
         impactWantDebris = wantDebris;
         SimObject *owner = getManager()->findObject(ownerId);
         // Original44dbad reads +48 even though the following OR4000 keeps the branch true.
         // Preserve that load, including the original first read fault for a null owner.
         BitSet32 ownerType = owner->getType();
         if ((ownerType & SimVehicleObjectType) | SSDestroyedVehicleObjectType)
            ownerReplayValue = static_cast<Vehicle *>( owner )->ownerClientId;
      } else {
         SimExplosion *explosion = new SimExplosion(*effectId,-1);
         explosion->setPosition(position);
         explosion->setAxis(axis,false);
         SimDebrisCloud *debris;
         if (wantDebris) {
            debris = new SimDebrisCloud(SS_IMPACT_DEBRIS_MASS,
               SS_IMPACT_DEBRIS_TYPEMASK,position,0.0f,Point3F(0.0f,0.0f,0.0f),SS_IMPACT_DEBRIS_IMPULSE,
               axis,SS_IMPACT_DEBRIS_ANGLE,Point3F(0.0f,0.0f,0.0f),SS_IMPACT_DEBRIS_SPAWN_TO);
         }
         getManager()->addObject(explosion);
         if (wantDebris) getManager()->addObject(debris);
      }
   } else {
      SimManager *server = SimGame::get()->getManager(SimGame::SERVER);
      if (server != getManager() && *effectId > 0) {
         Int32 *soundId = 0;
         if (definitionRecord) {
            if (definitionRecord->impactEffect == *effectId) soundId = &definitionRecord->impactSoundId;
            else if (definitionRecord->terrainImpactEffect == *effectId) soundId = &definitionRecord->terrainImpactSoundId;
            else if (definitionRecord->shieldImpactEffect == *effectId) soundId = &definitionRecord->shieldImpactSoundId;
         }
         // The original body plays the sound in both arms (the cached id and the table lookup).
         if (soundId) {
            if (*soundId < 0) *soundId = SimExplosionTable::lookup(*effectId,getManager())->soundID;
            if (*soundId > 0)
               Sfx::Manager::PlayAt(getManager(),*soundId,TMat3F(EulerF(0.0f,0.0f,0.0f),position),
                                    Point3F(0.0f,0.0f,0.0f));
         } else {
            const SimExplosionRecord *record = SimExplosionTable::lookup(*effectId,getManager());
            if (record->soundID > 0)
               Sfx::Manager::PlayAt(getManager(),record->soundID,TMat3F(EulerF(0.0f,0.0f,0.0f),position),
                                    Point3F(0.0f,0.0f,0.0f));
         }
      }
   }
   SimManager *server = SimGame::get()->getManager(SimGame::SERVER);
   if (server != getManager())
      leaveRenderSet();
}

//@WRITTEN 0x0044de5c Projectile::expiryValidity
bool Projectile::expiryValidity()
{
   // The kind-2 split.  Kind 2 ends the projectile: the authoritative manager forwards the
   // impact transform, any other leaves the render set.  Every other kind is suppressed
   // and continues.
   if( definitionRecord->passedTargetKind == SS_PROJDEF_TERMINATES_AT_TARGET )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
         forwardCurrentTransformIfActive( 0 );
      else
         leaveRenderSet();
      return false;
   }

   targetNotifyRegistered = 0;
   suppressed = 1;
   setMaskBits( NetMaskTargetLost );
   return true;
}

//@WRITTEN 0x0044debc Projectile::processEvent
bool Projectile::processEvent( const SimEvent *event )
{
   // Original dispatch: subtract 0x401, then 0x9 (-> 0x40a), then 0x29 (-> 0x433), carried by the tree's
   // shared SimTimer/SimMessage/SimDamage event types; anything else tail-calls SimMovement::processEvent
   // and returns its result. Each arm is a separate one-group function returning true.
   switch( event->type )
   {
      case SimTimerEventType:
         return handleMotionTickEvent( event );
      case SimMessageEventType:
         return handleDeleteEvent();
      case SimDamageEventType:
         return handleForwardTransformEvent();
      default:
         return SimMovement::processEvent( event );
   }
}

//@WRITTEN 0x0044deec Projectile::onAdd
bool Projectile::onAdd()
{
   if( alternateArm )
   {
      spawnImpactEffect( impactAxis, impactPosition, ownerReplayValue,
                         &impactEffectId, impactWantDebris );
      return SimMovement::onAdd();
   }
   if( !definitionRecord ) return false;   // stable build: never set up
   if( definitionRecord->setsTargetTypeBit )
      type |= SSTargetedProjectileObjectType;
   if( definitionRecord->isGuided )
      type |= SSGuidedProjectileObjectType;
   if( !SimMovement::onAdd() )
      return false;

   if( getId() == 0 )
      getManager()->assignId( this, 0 );

   if( isGhost() )
   {
      const UInt32 previewId = ownerClientId;
      if( ( previewId > 0x800 && previewId == ssProjectilePreviewGateId )
          || ( tracking && ssProjectilePreviewGateId != 0 ) )
      {
         SimGui::TSControl *control = dynamic_cast<SimGui::TSControl *>(
            getManager()->findObject( (SimObjectId) SS_AC_HUD_MANAGER_ID ) );
         if( control )
         {
            SimObject *attached = control->getObject();
            if( attached->getType() & SimProjectileObjectType )
               ssProjectilePreviewGateId = 0;
            else
            {
               ssProjectilePreviewObjectId = attached->getId();
               control->setObject( this, 0 );
               ssProjectilePreviewGateId = 0;
               previewFlag = 1;
            }
         }
      }
   }

   if( targetObject )
      deleteNotify( targetObject );

   addToSet( SimTimerSetId );
   launchProjectile();
   if( definitionRecord->emitsSmoke
       && SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
      stampSmokeTime();

   renderedThisFrame = 0;
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      addToSet( "MissionCleanup" );
      if( tracking )
      {
         ForceScopeHandler::find( getManager() )->forceScope( this, 999.0f );
      }
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager()
       && definitionRecord->lightRange > 0.0f
       && ssWeaponDynamicLighting )
   {
      dynamicLightSetLatch = 1;
      addToSet( 0xe );
   }

   SimContainer *root = 0;
   root = findObject( getManager(), SimRootContainerId, root );
   root->addObject( this );

   if( tracking && targetObject )
   {
      const float targetDistance = m_dist( getTransform().p,
         static_cast<SimMovement *>( targetObject )->getTransform().p );
      artilleryRange = 0.1f * targetDistance;
      if( spawnImpactSource )
         spawnImpactSource->notifyArtilleryFired( getId() );
   }
   return true;
}

//@WRITTEN 0x0044e1ec Projectile::onRemove
void Projectile::onRemove()
{
   // Independent tests in order; fields are not cleared by these operations.
   if( targetObject )
      clearNotify( targetObject );

   if( previewFlag )
      bindPreviewControlObject();

   if( dynamicLightSetLatch )
      removeFromSet( 0xe );

   SimMovement::onRemove();
}

//@WRITTEN 0x0044e234 Projectile::postProjectileImpactEvent
void Projectile::postProjectileImpactEvent()
{
   impactEventPosted = 1; // independent from the re-entry latch
   SimMessageEvent::post( this, getManager()->getCurrentTime() + SS_IMPACT_EVENT_DELAY, 0 );
}

//@WRITTEN 0x0044e2bc Projectile::handleDeleteEvent
bool Projectile::handleDeleteEvent()
{
   deleteObject(); // SimObject::deleteObject
   return true;
}

//@WRITTEN 0x0044e2c4 Projectile::handleForwardTransformEvent
bool Projectile::handleForwardTransformEvent()
{
   forwardCurrentTransformIfActive( 0 );
   return true;
}

//@WRITTEN 0x0044e2d0 Projectile::handleMotionTickEvent
bool Projectile::handleMotionTickEvent( const SimEvent *event )
{
   updateProjectileMotion( static_cast<const SimTimerEvent *>( event )->timerInterval );
   return true;
}

//@WRITTEN 0x0044e2dc Projectile::processQuery
bool Projectile::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return prepareAndSubmitProjectileImage( static_cast<SimRenderQueryImage *>( query ) );

      case SimCollisionImageQueryType:
         return publishTransformToQueryTarget( static_cast<SimCollisionImageQuery *>( query ) );

      case SimObjectTransformQueryType:
      {
         SimObjectTransformQuery *transformQuery = static_cast<SimObjectTransformQuery *>( query );
         transformQuery->tmat = getTransform();
         Point3F displacement = getLinearVelocity();
         const float elapsed = getManager()->getCurrentTime() - spawnTime;
         displacement *= elapsed; // original +194 * ((mgr+80)-+3ec), scaled in place
         transformQuery->tmat.p += displacement;
         break;
      }

      case SimLightQueryType:
      {
         if( alternateArm )
            return false;
         SimLightQuery *lightQuery = static_cast<SimLightQuery *>( query );
         lightQuery->count = 1;
         lightQuery->light[0] = &dynamicLight;
         lightQuery->ambientIntensity.set();
         break;
      }

      case SimCameraQueryType:
      {
         SimCameraQuery *cameraQuery = static_cast<SimCameraQuery *>( query );
         cameraQuery->cameraInfo.fov = 0.89f;
         cameraQuery->cameraInfo.nearPlane = 0.3f;
         cameraQuery->cameraInfo.farPlane = 10000000.0f;
         findHudObject( getManager() )->refreshCanvasGeometry( &cameraQuery->cameraInfo );
         TMat3F &cameraTransform = cameraQuery->cameraInfo.tmat;

         Point3F forward = getLinearVelocity();
         if( componentsNegligible( forward ) )
            bindPreviewControlObject();
         else
            forward.normalize();

         cameraTransform.identity();
         if( forward.x == 0.0f && forward.y == 0.0f )
            cameraTransform.postRotateX( -SS_PROJECTILE_CAMERA_QUARTER_TURN );
         else
         {
            cameraTransform.postRotateX( m_asinSafe( forward.z ) );   // stable build: domain guard, no Borland math-error box (m_domain.h)
            cameraTransform.postRotateZ( m_atan( forward.x, forward.y ) - SS_PROJECTILE_CAMERA_QUARTER_TURN );
         }
         cameraTransform.p = getTransform().p;

         Point3F chaseOffset( 0.0f, -5.0f, 1.0f );
         Point3F rotatedOffset;
         m_mul( chaseOffset, static_cast<const RMat3F &>( cameraTransform ), &rotatedOffset );
         cameraTransform.p += rotatedOffset;
         cameraTransform.flags |= 2;

         Point3F displacement = getLinearVelocity();
         const float elapsed = getManager()->getCurrentTime() - spawnTime;
         displacement *= elapsed;
         cameraTransform.p += displacement;
         cameraTransform.flags |= 2;

         SimTerrain *terrain = static_cast<SimTerrain *>( getManager()->findObject( 8 ) );
         CollisionSurface surface;
         if( !terrain->getSurfaceInfo( Point2F( cameraTransform.p.x, cameraTransform.p.y ), &surface ) )
            break;

         if( cameraTransform.p.z - surface.position.z < 3.0f )
            cameraTransform.p.z = surface.position.z + 3.0f;
         else if( cameraTransform.p.z - surface.position.z > 130.0f )
            bindPreviewControlObject();
         break;
      }

      default:
         return SimMovement::processQuery( query ); // table entries 0x404..0x406 and the out-of-range jump
   }
   return true;
}

//@WRITTEN 0x0044ead0 Projectile::prepareAndSubmitProjectileImage
bool Projectile::prepareAndSubmitProjectileImage( SimRenderQueryImage *query )
{
   if( alternateArm )
      return false;

   TSRenderContext *renderContext = query->renderContext;
   GFXSurface *surface = renderContext->getSurface();
   renderImageTransform() = getTransform(); // exact 13-dword copy of the transform

   Point3F velocity = getLinearVelocity();
   if( spawnImpactByte )
   {
      Point3F direction = velocity;
      if( m_asm_dot3( &direction, &direction ) > 0.001f )
      {
         direction.normalize();
         renderImageApi().faceDirection( direction );
      }
   }

   const float elapsed = getManager()->getCurrentTime() - spawnTime;
   velocity *= elapsed;
   renderImageTransform().p += velocity;
   renderImageTransform().flags |= RMat3F::Matrix_HasTranslation;

   if( definitionRecord->lightRange > 0.0f && ssWeaponDynamicLighting )
   {
      dynamicLight.setPosition( renderImageTransform().p );
   }

   fastTrail = ( surface->getCaps() & 1 ) != 0;
   bool translucent = ( fastTrail || SimExplosion::SoftwareTranslucency
         || !definitionRecord->opaqueShapeName[0] )
       && definitionRecord->translucentShapeName[0];

   if( !renderedThisFrame || translucent != renderImage.drawTranslucent )
   {
      if( translucent && !renderImage.translucentShape )
         loadShapeAndCreateInstance( definitionRecord->translucentShapeName,
            &renderImage.translucentShape, &renderImage.translucentThread,
            &translucentShapeResource );
      else if( !translucent && !renderImage.nonTranslucentShape )
         loadShapeAndCreateInstance( definitionRecord->opaqueShapeName,
            &renderImage.nonTranslucentShape, &renderImage.nonTranslucentThread,
            &opaqueShapeResource );

      // The helper selects these exact typed shape/thread members, updates the
      // image type and drawTranslucent flag, and transfers the old thread position when possible.
      renderImageApi().setTranslucent( translucent );
   }

   renderImageApi().setSortValue( renderContext->getCamera() );
   if( definitionRecord->facesCamera )
      renderImageApi().faceAwayCamera( *renderContext, true );

   query->count = 1;
   query->image[0] = reinterpret_cast<SimRenderImage *>( &renderImage );
   renderedThisFrame = 1;
   return true;
}

//@WRITTEN 0x0044eda0 Projectile::publishTransformToQueryTarget
bool Projectile::publishTransformToQueryTarget( SimCollisionImageQuery *query )
{
   query->count = 1;
   query->image[0] = collisionSphere;
   collisionSphere->transform = getTransform(); // 13-dword copy of the transform
   return true;
}

//@WRITTEN 0x0044edd0 Projectile::loadShapeAndCreateInstance
void Projectile::loadShapeAndCreateInstance(
   const char *name, TSShapeInstance **shapeOut,
   TSShapeInstance::Thread **threadOut, Resource<TSShape> *resource )
{
   // Takes this, the name and shapeOut, then Resource<TSShape>* and Thread**.
   // findObject(2) is the manager's virtual lookup;
   // the SimResource typed accessor retrieves its ResourceManager.
   ResourceManager *resourceManager = SimResource::get( getManager() );
   *resource = resourceManager->load( name, true );

   // The original code allocates 0x108 bytes, calls ShapeInstance's constructor only on a non-null
   // result, and stores null otherwise. It then enters the animation branch without a null guard.
   *shapeOut = new TSShapeInstance( *resource, *resourceManager );

   // The original reloads the manager after resource creation; manager may have changed while
   // the shape was loading, so do not reuse the entry-time pointer above.
   if( definitionRecord->animatesShape && !getManager()->isServer() )
   {
      *threadOut = (*shapeOut)->CreateThread();
      (*threadOut)->setTimeScale( (*threadOut)->getSequence().fDuration );
      (*shapeOut)->animateRoot();
   }
}

IMPLEMENT_PERSISTENT_TAG( Projectile, ProjectilePersTag );

// The defId == 0 arm of the position writer, a function of its own in the
// image.  packPositionUpdateToStream writes the zero marker and then calls it.
//@WRITTEN 0x0044eea8 Projectile::packPositionUpdate
void Projectile::packPositionUpdate( Net::GhostManager *ghostManager, BitStream *stream )
{
   if( !impactEffectRecorded )
   {
      impactPosition = getTransform().p;
      impactAxis.set( 0.0f, 0.0f, 1.0f );
      impactEffectId = -1;
      impactWantDebris = 0;
      ownerReplayValue = 0;
   }

   SSPositionRecord positionRecord;
   SimTerrain *terrain = dynamic_cast<SimTerrain *>( getManager()->findObject( 8 ) );
   if( terrain )
      positionRecord.terrain = terrain;
   bool changed;
   bool needFull;
   positionRecord.detectChange( impactPosition,
                           &changed, &needFull );
   positionRecord.packPosition( stream, true );
   stream->writeNormalVector( &impactAxis, 3, 3 );

   if( impactEffectId < 0 )
      impactEffectId = 0x55d1b;
   stream->writeInt( impactEffectId - IDDTS_EXP_S, 8 );
   stream->writeFlag( impactWantDebris );
   stream->writeFlag( ghostManager->getOwner()->getId() == ownerReplayValue );
}

// The defId == 0 record: unpackMovementUpdate tail-calls this separate original function.
//@WRITTEN 0x0044efe8 Projectile::unpackImpactRecord
void Projectile::unpackImpactRecord( Net::GhostManager *ghostManager, BitStream *stream )
{
   impactEffectRecorded = 1;
   // The original record is built, pointed at the terrain unconditionally and unpacked inline.
   SSPositionRecord record;
   record.terrain = static_cast<SimTerrain *>(
      ghostManager->getManager()->findObject( 8 ) );
   record.unpack( stream );
   impactPosition = record.position;
   stream->readNormalVector( &impactAxis, 3, 3 );

   impactEffectId = stream->readInt( 8 ) + IDDTS_EXP_S;
   if( impactEffectId == 0x55d1b )
      impactEffectId = -1;
   impactWantDebris = stream->readFlag();
   ownerReplayValue = 0;
   if( stream->readFlag() )
   {
      SimManager *connectionManager = ghostManager->getManager();
      PlayerPacketStreamClient *playerPSC = static_cast<PlayerPacketStreamClient *>( connectionManager->findObject( PlayerPSCId ) );
      if( playerPSC && playerPSC->ssGetControlObject() )
         ownerReplayValue = playerPSC->ssGetControlObject()->getId();
   }
   alternateArm = 1;
}

//@WRITTEN 0x0044f13c Projectile::packPositionUpdateToStream
void Projectile::packPositionUpdateToStream( Net::GhostManager *ghostManager,
                                             BitStream *stream )
{
   if( impactEventPosted )
   {
      stream->writeInt( 0, 6 );
      packPositionUpdate( ghostManager, stream );
      return;
   }

   SimManager *manager = getManager();
   const float now = manager->getCurrentTime();
   SimObject *source = manager->findObject( ownerObjectId );
   if( source && !( source->getType() & ssProjectileSourceTypeMask ) )
      source = 0;

   // A source vehicle whose client is the receiving one already knows where the shot left.
   Vehicle *vehicle = 0;
   bool sameClient;
   if( source && ( source->getType() & SimVehicleObjectType ) )
   {
      vehicle = static_cast<Vehicle *>( source );
      sameClient = vehicle->ownerClientId == ghostManager->getOwner()->getId();
   }
   else
      sameClient = false;

   stream->writeInt( definitionId, 6 );
   Int32 sourceIndex = source ? ghostManager->getGhostIndex( static_cast<SimNetObject *>( source ) ) : -1;
   if( stream->writeFlag( sourceIndex != -1 ) )
      stream->writeInt( sourceIndex, 10 );

   Int32 targetIndex;
   if( targetObject )
      targetIndex = ghostManager->getGhostIndex( static_cast<SimNetObject *>( targetObject ) );
   stream->writeFlag( ( definitionRecord->isGuided || tracking )
                      && targetNotifyRegistered && targetIndex >= 0 );
   stream->writeFlag( tracking );

   SSPositionRecord positionRecord;
   SimTerrain *terrain = dynamic_cast<SimTerrain *>( getManager()->findObject( 8 ) );
   if( terrain )
      positionRecord.terrain = terrain;
   bool positionChanged;
   bool needFullPosition;
   positionRecord.detectChange( getTransform().p,
                           &positionChanged, &needFullPosition );
   positionRecord.packPosition( stream, true );

   Point3F direction = getLinearVelocity();
   float speed = m_Point3F_len( &direction );
   if( speed > 1.0e-5f )
      direction *= 1.0f / speed;
   else
   {
      speed = 0.0f;
      direction.set( 0.0f, 0.0f, -1.0f );
   }
   stream->writeNormalVector( &direction, 16, 13 );

   const bool includeSpeed = inheritOwnerVelocity || definitionRecord->acceleration > 0.0f
                          || definitionRecord->appliesForce || velocityAlreadySet;
   if( stream->writeFlag( includeSpeed ) )
      stream->writeInt( speed, 12 );

   if( definitionRecord->gatedByArming )
   {
      if( !stream->writeFlag( armed ) )
      {
         const float armIn = ( chargeThreshold - now ) / 30.0;
         stream->writeFloat( armIn, 12 );
      }
      if( definitionRecord->cruises && definitionRecord->gatedByOwnerRange )
         stream->writeFlag( ownerRangeLatch );
      if( stream->writeFlag( projectileGateOpen( this ) ) )
      {
         if( !stream->writeFlag( suppressed ) )
         {
            const float burnIn = ( burnIntervalAt - now ) / 30.0;
            stream->writeFloat( burnIn, 12 );
         }
         if( definitionRecord->isGuided && !stream->writeFlag( turnRateSelector ) )
         {
            const float rateIn = ( rateTimeoutAt - now ) / 30.0;
            stream->writeFloat( rateIn, 12 );
         }
      }
   }

   if( targetNotifyRegistered && targetIndex >= 0 )
   {
      stream->writeInt( targetIndex, 10 );
      stream->writeInt( targetBindingArgument, 3 );
   }

   // The trail: where the shot is relative to its source vehicle, for a client that did not fire it.
   correctionDuration = 0.5f - ( now - launchTime );
   const Int32 trailAge = correctionDuration * 256.0f;
   bool writeTrail = trailAge > 0 && vehicle && inheritOwnerVelocity;
   if( writeTrail && !sameClient )
   {
      UInt8 ahead;
      Point3F offset = getTransform().p - vehicle->getTransform().p;
      Point3F forward;
      vehicle->getTransform().getRow( 1, &forward );
      writeTrail = offAxisFraction( offset, forward, &ahead ) < vehicle->updateScopeRangeExtents()
                   && ahead;
   }

   Point3F trailOffset;
   float trailDistance;
   if( writeTrail )
   {
      trailOffset = getTransform().p;
      trailOffset -= vehicle->getTransform().p;
      trailDistance = m_Point3F_len( &trailOffset );
      if( trailDistance > 1.0f && trailDistance < 327.64f )
         trailOffset *= 1.0f / trailDistance;
      else
         writeTrail = false;
   }

   if( stream->writeFlag( writeTrail ) )
   {
      stream->writeInt( trailAge - 1, 8 );
      stream->writeNormalVector( &trailOffset, 9, 7 );
      stream->writeInt( trailDistance * 25.0f, 13 );
   }
}

// This is the production create reader. The older SSProjectileGhost helper has
// a different layout and deliberately omitted effects; it is not this pair.
//@WRITTEN 0x0044f7d8 Projectile::unpackMovementUpdate
void Projectile::unpackMovementUpdate( Net::GhostManager *ghostManager,
                                                            BitStream *stream )
{
   definitionId = stream->readInt( 6 );
   if( definitionId == 0 )
   {
      unpackImpactRecord( ghostManager, stream );
      return;
   }

   definitionRecord = findProjectileDefinitionRecord( definitionId );
   // stable build: the reader and onAdd use definitionRecord without a test.  A stock server sends
   // only the id of a projectile it fired, which its data defines; an id this client's data does not
   // define is an invalid packet (the ghost manager then deletes the object), read no further.
   if( !definitionRecord )
   {
      Net::setLastError( "Invalid packet." );
      return;
   }
#line 2143
   SimNetObject *source = 0;
   ownerClientId = 0;
   if( stream->readFlag() )
   {
      const Int32 sourceIndex = stream->readInt( 10 );
      source = ghostManager->resolveGhost( sourceIndex );
      if( source )
      {
         if( ( source->getType() & ssProjectileSourceTypeMask ) == 0 )
            source = 0;
      }
      if( source )
      {
         ownerObjectId = source->getId();
         if( source && ( source->getType() & SimVehicleObjectType ) )
            ownerClientId = static_cast<Vehicle *>( source )->ownerClientId;
      }
   }

   targetNotifyRegistered = stream->readFlag();
   if( stream->readFlag() )
   {
      latchArtilleryTracking( 0 );
   }

   // The position record is pointed at the terrain unconditionally, as in unpackImpactRecord.
   TMat3F transform;
   SSPositionRecord positionRecord;
   positionRecord.terrain = static_cast<SimTerrain *>(
      ghostManager->getManager()->findObject( 8 ) );
   positionRecord.unpack( stream );
   transform.p = positionRecord.position;
   Point3F direction;
   stream->readNormalVector( &direction, 16, 13 );
   transform.RMat3F::identity();
   transform.setRow( 1, direction );

   if( stream->readFlag() )
   {
      velocityAlreadySet = 1;
      const float speed = stream->readInt( 12 );
      direction *= speed;
      setLinearVelocity( direction );
   }
   else
      velocityAlreadySet = 0;

   if( definitionRecord->gatedByArming )
   {
      armed = stream->readFlag();
      if( !armed )
         chargeThreshold = stream->readFloat( 12 ) * 30.0f;
      if( definitionRecord->cruises && definitionRecord->gatedByOwnerRange )
         ownerRangeLatch = stream->readFlag();
      if( stream->readFlag() )
      {
         suppressed = stream->readFlag();
         if( !suppressed )
            burnIntervalAt = stream->readFloat( 12 ) * 30.0f;
         if( definitionRecord->isGuided )
         {
            turnRateSelector = stream->readFlag();
            if( !turnRateSelector )
               rateTimeoutAt = stream->readFloat( 12 ) * 30.0f;
         }
      }
   }

   if( targetNotifyRegistered )
   {
      const Int32 targetIndex = stream->readInt( 10 );
      targetObject = ghostManager->resolveGhost( targetIndex );
      targetBindingArgument = stream->readInt( 3 );
      // stable build: following a target reads it as a SimMovement; a ghost of another kind counts as none
      if( ( definitionRecord->isGuided || tracking ) && !dynamic_cast<SimMovement *>( targetObject ) )
         targetObject = 0;
#line 2216
      if( targetObject )
         setTargetObject( targetObject, targetBindingArgument );
   }

   // The launch correction: the offset from the source's position, spread over the duration.
   if( stream->readFlag() )
   {
      correctionDuration = ( stream->readInt( 8 ) + 1 ) * 0.00390625f;
      stream->readNormalVector( &correctionVelocity, 9, 7 );
      const float magnitude = stream->readInt( 13 ) * 0.039999999f;
      correctionVelocity *= magnitude;
      if( source )
      {
         correctionVelocity -= transform.p;
         correctionVelocity += static_cast<SimMovement *>( source )->getTransform().p;
         transform.p += correctionVelocity;
         correctionVelocity /= correctionDuration;
      }
      else
         correctionDuration = -1.0f;
   }

   transform.flags |= TMat3F::Matrix_HasRotation | TMat3F::Matrix_HasTranslation;
   setPosition( transform, true );
   if( targetNotifyRegistered && !targetObject )
      targetNotifyRegistered = 0;
}

//@WRITTEN 0x0044ff8c Projectile::packUpdate
DWORD Projectile::packUpdate( Net::GhostManager *manager, DWORD mask,
                                                   BitStream *stream )
{
   // Mask bit 0x8000 selects the full positional/update record; otherwise the only
   // emitted value is the first status byte. The return is literal zero on both arms.
   if( mask & NetMaskRecord )
   {
      packPositionUpdateToStream( manager, stream );
      return 0;
   }

   stream->writeFlag( targetNotifyRegistered );
   return 0;
}

//@WRITTEN 0x0044ffb8 Projectile::unpackUpdate
void Projectile::unpackUpdate( Net::GhostManager *ghostManager,
                                                    BitStream *stream )
{
   // Only an object already attached to a manager is an incremental update. The other
   // arm is the complete create record and returns immediately from unpackMovementUpdate.
   if( !getManager() )
   {
      unpackMovementUpdate( ghostManager, stream );
      return;
   }

   if( !stream->readFlag() && targetNotifyRegistered )
   {
      setTargetObject( 0, 2 );
      if( tracking )
      {
         tracking = 0;
         setLinearVelocity( Point3F( getLinearVelocity().x * 0.8f, getLinearVelocity().y * 0.8f,
                                     getLinearVelocity().z ) );
      }
   }
}

//@WRITTEN 0x00450090 Projectile::offAxisFraction
float Projectile::offAxisFraction( const Point3F &offset, const Point3F &axis,
                                            UInt8 *aheadOfAxis )
{
   // The original helper takes `this` and never reads it. The division has no guard: a zero-length
   // offset divides zero by zero, as in the original.
   const float along = m_dot( offset, axis );
   *aheadOfAxis = along > 0.0f;
   Point3F perpendicular;
   perpendicular = offset - axis * along;
   return m_dot( perpendicular, perpendicular ) / m_dot( offset, offset );
}

//@WRITTEN 0x0045016c Projectile::getUpdatePriority
float Projectile::getUpdatePriority( CameraInfo *focusObject,
                                                          DWORD,
                                                          int )
{
   // The original slot is SimNetObject::getUpdatePriority's vtable position.
   // The original body treats CameraInfo as precisely its declared record: camera pointer, world
   // position, orientation axis, and FOV fraction. The mask/skip arguments are popped/ignored.
   if( !( focusObject->camera->getType() & SimVehicleObjectType ) )
      return 0.5f;

   Vehicle *viewer = static_cast<Vehicle *>( focusObject->camera );
   const bool isOwner = viewer->getId() == ownerObjectId;
   Point3F offset = getTransform().p - focusObject->pos;
   Point3F relativeVelocity = getLinearVelocity() - viewer->getLinearVelocity();
   // The body calls m_Point3F_lenf here. It is the approximate
   // bit-hack length, distinct from m_Point3F_len's square root.
   const float length = m_Point3F_lenf( &offset );
   Point3F direction = offset;
   if( length > 0.1f )
   {
      const float inverseLength = 1.0f / length;
      direction.x *= inverseLength;
      direction.y *= inverseLength;
      direction.z *= inverseLength;
   }

   float approach;
   if( isOwner )
      approach = 1.0f;
   else
   {
      approach = -m_dot( direction, relativeVelocity );
      if( approach < -1.0f )
         approach = -1.0f;
      else if( approach > 1.0f )
         approach = 1.0f;
   }

   float aim;
   if( isOwner )
      aim = 1.0f;
   else
   {
      UInt8 ahead;
      const float radiusSquared = focusObject->fov * focusObject->fov;
      const float fraction = offAxisFraction( offset, focusObject->orientation, &ahead );
      if( ahead )
      {
         if( fraction < radiusSquared )
            aim = 1.0f;
         else
            aim = 1.0f - ( fraction - radiusSquared ) / ( 1.0f - radiusSquared );
      }
      else
         aim = fraction - 1.0f;
   }

   const float range = (float)( ( (long double)( 1000.0f - length ) ) * 0.001L );
   return ( approach + aim + range ) * 0.33f;
}
