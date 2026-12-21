#ifndef _SS_SHIPPED_PROJECTILE_H_
#define _SS_SHIPPED_PROJECTILE_H_

// Original Projectile layout and recovered virtual surface.
// Registration and production allocation are validated in the candidate image.
// This names the original 0x488-byte object using its actual typed components and code-sized
// fields. Storage nothing reads is kept at its observed width and says so.

#include <simMovement.h>
#include <simCollision.h>
#include <resManager.h>
#include <ts_shape.h>
#include <fxRenderImage.h>
#include <ts_light.h>
#include <ssProjectileDefinitionStore.h>

class Vehicle;
namespace Net { class GhostManager; }
class BitStream;

class Projectile : public SimMovement
{
public:
   // The ghost update bits.
   enum
   {
      NetMaskTargetLost    = 0x0001,   // the target is gone or the projectile is suppressed
      NetMaskTargetChanged = 0x0002,   // the tracked target or its aim point changed
      NetMaskRecord        = 0x8000    // packUpdate's positional/update record
   };

   DECLARE_PERSISTENT( Projectile );
   Projectile();
   void initializeProjectileFields();
   Projectile( Int32 definitionId, const TMat3F &muzzle,
                                   const Point3F &shooterVelocity, SimObjectId ownerId );
   Projectile( Int32 definitionId, const TMat3F &muzzle, SimObjectId ownerId );
   void setShooterVelocity( const Point3F &velocity );
   virtual ~Projectile();
   virtual bool processEvent( const SimEvent *event );
   virtual bool processQuery( SimQuery *query );
   virtual DWORD packUpdate( Net::GhostManager *manager, DWORD mask, BitStream *stream );
   virtual void unpackUpdate( Net::GhostManager *manager, BitStream *stream );
   void applyHorizontalVelocityScale( const Point3F &velocity );
   void latchArtilleryTracking( Vehicle *source );             // tracking, spawn-impact source, range 0
   TMat3F &renderImageTransform() {
      return renderImage.transform;
   }
   // setPosition by reference with force on; the by-value copy is made inside the inline (the
   // constructors and launchProjectile's facesCamera arm save a different register around it).
   void forcePosition( const TMat3F &mat ) { setPosition( mat, true ); }
   fxRenderImage &renderImageApi() {
      return renderImage;
   }
   void updateProjectileMotion( float timerInterval ); // process-event target (wrapper)
   bool checkTerrainSurfaceCrossing( const Point3F &start, Point3F &end,
                                    CollisionSurface *surface );
   bool sweepProjectileSegment( const Point3F &start, Point3F &end,
                                SimCollisionInfo *info ); // true means stop at impact
   void handleObjectImpact( SimCollisionInfo *info, bool wantDebris );
   bool isPositionObstructed( const Point3F &position );
   bool publishTransformToQueryTarget( SimCollisionImageQuery *query );
   bool prepareAndSubmitProjectileImage( SimRenderQueryImage *query );
   void loadShapeAndCreateInstance( const char *shapeName, TSShapeInstance **shapeOut,
                                    TSShapeInstance::Thread **threadOut,
                                    Resource<TSShape> *resource );
   bool handleDeleteEvent();
   bool handleForwardTransformEvent();
   bool handleMotionTickEvent( const SimEvent *event );
   void setTargetObject( SimObject *target, Int32 mode );

   // New slots follow SimMovement's recovered end. These retain the original projectile
   // vtable byte positions.
   virtual void onDeleteNotify( SimObject *object );
   virtual bool onAdd();
   virtual void onRemove();
   virtual float getUpdatePriority( CameraInfo *focusObject, DWORD updateMask, int updateSkips );
   virtual void launchProjectile();
   virtual void stampSmokeTime();
   virtual void emitSmokePuff();
   virtual bool thrustStep( float dt );
   virtual void guidanceStep( float dt );
   virtual void spawnImpactEffect( const Point3F &axis, const Point3F &position,
                                   SimObjectId ownerId, const Int32 *effectId,
                                   bool wantDebris ); // ABI grounded in ssProjectile.h's three-source audit
   virtual bool expiryValidity();
   bool latchChargeReachedFlag( const float &now );
   bool shouldProjectileCollide( UInt32 worldMask );
   bool isWithinFourUnits( const Point3F *vector );
   bool checkProjectilePassedTarget( float dt );
   bool checkProjectileRangeExpired( Point3F &proposedPosition );
   void markProjectileArmedAndClearFuse();
   float offAxisFraction( const Point3F &offset, const Point3F &axis, UInt8 *aheadOfAxis );
   float updateGroundProbe( Point3F *normalOut );
   void checkProximityFuseTriggered( const Point3F &position );
   void refreshGroundClearance();
   void forwardCurrentTransformIfActive( bool wantDebris );
   void forwardTransformUpdate( const Point3F &axis, const Point3F &position,
                                const Int32 *effectId, SimObjectId ownerId,
                                bool wantDebris );
   void packPositionUpdate( Net::GhostManager *manager, BitStream *stream );
   void packPositionUpdateToStream( Net::GhostManager *manager, BitStream *stream );
   void unpackImpactRecord( Net::GhostManager *manager, BitStream *stream );
   void unpackMovementUpdate( Net::GhostManager *manager, BitStream *stream );
   void bindPreviewControlObject();
   void leaveRenderSet();
   void postProjectileImpactEvent();
   void postBlastEventForImpact( SimCollisionInfo *info );
   void postBlastDamageEvent( const Point3F *position );
   void chargeWeaponEnergyForShot( float now );
   bool fireTimerGateOpen() const
   {
      return !definitionRecord->gatedByArming ||
         ( armed && !suppressed && ( !definitionRecord->gatedByOwnerRange || ownerRangeLatch ) );
   }
   bool isAccelerating() const { return definitionRecord->acceleration > 0.0f; }
   void reflectVelocityOffSurface( const Point3F &normal, const Point3F &position );
   bool armWeaponFireTimers();

   UInt8 previewFlag;            // processQuery's preview flag
   UInt32 ownerClientId;       // the client id a ghost compares with the preview gate id (ssProjectilePreviewGateId); the constructor sets 0xffffffff (none)
   SimCollisionSphereImage *collisionSphere;
   Int32 definitionId;
   const SSProjectileDefinitionRecord *definitionRecord; // original shared 0x164-byte row
   Point3F shooterVelocity;
   SimObjectId ownerObjectId;
   Resource<TSShape> opaqueShapeResource;
   Resource<TSShape> translucentShapeResource;
   fxRenderImage renderImage; // original typed member
   float smokeStamp;
   TS::Light dynamicLight;

   UInt8 dynamicLightSetLatch;
   UInt8 terrainClear;
   Point3F velocityDelta;
   float launchTime;
   float expiryTime;
   float chargeThreshold;
   bool armed;
   float burnIntervalAt;              // used as a float cooldown stamp
   bool suppressed;
   float rateTimeoutAt;              // used as a float next-fire stamp
   bool turnRateSelector;
   UInt8 terminalVelocityLatch;
   float damageScale;
   void setDamageScale( float scale ) { damageScale = scale; }   // inlined by value (Weapon::spawnProjectile)
   float correctionDuration;      // initialized to -1.0f; client motion countdown
   Point3F correctionVelocity;   // client position-correction vector
   float spawnTime;
   SimObject *targetObject;
   UInt8 targetLeads;
   Point3F targetQueryPoint;
   Int32 targetBindingArgument;
   UInt8 fireTimerState;
   UInt8 leftOwner;
   UInt8 rollCorrectionSide;
   bool ownerRangeLatch;
   UInt8 clearanceFresh;
   float groundClearance;
   UInt8 fuseLit;
   float groundHeight;
   Point3F groundNormal;
   bool tracking;
   UInt8 spawnImpactByte;        // set by spawn impact helper
   UInt8 terminalTurnLatch;       // cleared by construction; set after terminal guidance
   Vehicle *spawnImpactSource; // set from the impact-owner pointer
   float artilleryRange;
   Point3F aimPoint;
   UInt8 impactEffectRecorded;
   bool impactWantDebris;
   Int32 impactEffectId;
   UInt32 ownerReplayValue;       // the shooting vehicle's owner client id: passed to the impact effect, and pack sends whether it is the ghost owner's
   Point3F impactPosition;
   Point3F impactAxis;
   Point3F cachedTargetPosition;
   Point3F cachedTargetVelocity;
   UInt8 inheritOwnerVelocity;
   bool targetNotifyRegistered;
   UInt8 reservedByte;               // never read; the constructor clears it
   UInt8 velocityAlreadySet;
   UInt8 wasApproaching;
   UInt8 renderedThisFrame;      // render-query once-per-frame latch
   UInt8 fastTrail;
   UInt8 alternateArm;
   UInt8 impactEffectHandedOff;
   UInt8 impactEventPosted;
};


// read-only type-mask words in the original .data.
extern UInt32 ssProjectileCollisionMask;

// the sweep type masks (default, and the definition-flag alternate).
extern UInt32 gProjectileSweepMask;
extern UInt32 gProjectileSweepMaskGround;

// Shared, compiled visibility cull used by Projectile and beam effect spawning.
bool projectilePointVisibleToLocalView( SimManager *manager,
                                                  const Point3F *point,
                                                  SimObjectId ownerId );

// Expected sizeof from original RTTI record: 0x488.
// Constructor member-initialization order is recovered and compared against the original.

#endif
