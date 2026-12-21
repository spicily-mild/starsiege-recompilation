//
// ssWeapon.cpp -- the Weapon object and WeaponArrayMountEvent: the module that follows the WeaponArray module.
// Split from ssWeaponArray.cpp.
//
#include <simTerrain.h>
#include <ssSubsystemQueries.h> // the header statics lead the module, armor first
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

#include <netPacketStream.h>
#include <weaponArrayMountEvent.h>
#include <ssPlayerRep.h>
#include <ssHercQuery.h>
#include <simGame.h>
#include <ssScaledInstance.h>
#include <esBeam.h>
#include <projectile.h>
#include <ssVehicleClass.h>
#include <d_caps.h>
#include <g_surfac.h>
#include <simExplosion.h>
class Vehicle;
#include <weaponArray.h>
#include <soundFX.h>

UInt8 ssWeaponDynamicLighting = 0;
#include <ssTickTargetGate.h>
#include <ssRandomScale.h>


extern "C" Int32 ssVehicleDefHardPointDamageRow( Int32 id, Int32 mount, Int32 *linkCode,
                                                 float *rowDamage );   // ssVehicleDefs.cpp
SSWeaponTypeDefinition *findGlobalTypeById( Int32 typeId );




// Three helpers over a vector of four-byte values that open the module after the header statics: find the position of
// a value, append a value unless it is there, and remove the first entry equal to a value. The
// vector is a Vector<void *>.
static void **findInIntVector( Vector<void *> *v, void *value )
{
   void **p;
   for( p = v->begin(); p != v->end(); p++ )
      if( *p == value )
         break;
   return p;
}

static void appendIfAbsent( Vector<void *> *v, void *value )
{
   if( findInIntVector( v, value ) == v->end() )
      v->push_back( value );
}

static void eraseFoundEntryFromVector( Vector<void *> *v, void *value )
{
   void **p = findInIntVector( v, value );
   if( p != v->end() )
      v->erase( p );
}

// The burst's scheduled shot; the message is the shot's index.
//@ 0x00499028
bool Weapon::onSimMessageEvent( const SimMessageEvent *event )
{
   fireBurstShot( event->message );
   return true;
}


//@ 0x00499034
bool Weapon::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimMessageEvent );
   }
   return Parent::processEvent( event );
}


// The weapon's two queries.  The render query is the attached muzzle effect's image; the light query hands out the weapon's
// own light, moved to the mount's muzzle offset.
//@ 0x0049904c
bool Weapon::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return onSimRenderQueryImage( (SimRenderQueryImage *) query );

      case SimLightQueryType:
      {
         TMat3F mount = *mountRecord->getWorldTransform();
         mount.preTranslate( typeDefinition->shots[ 0 ].offset );
         light.setPosition( mount.p );

         SimLightQuery *lights = (SimLightQuery *) query;
         lights->count = 1;
         lights->light[ 0 ] = &light;
         lights->ambientIntensity.set( 0.0f, 0.0f, 0.0f );
         return true;
      }
   }
   return Parent::processQuery( query );
}


// The by-name twin of the fx loaders -- load the shape, drop the one held before, build its instance and start a thread on
// it at position 0 with a time scale of 1.
//@ 0x00499148
void Weapon::loadShapeAndThreadByName( const char *name, TSShapeInstance **shape, TSShapeInstance::Thread **thread )
{
   ResourceManager *rm = SimResource::get( manager );
   lightResource = rm->load( name, true );
   *shape = new TSShapeInstance( lightResource, *rm );
   *thread = (*shape)->CreateThread();
   (*thread)->setTimeScale( 1.0f );
   (*thread)->SetPosition( 0.0f );
   (*shape)->animateRoot();
}


// The attached effect's render image.  The translucent or the opaque shape is chosen as the fx do, loaded the first time it is
// wanted; the first frame starts the effect's clock; the image sits at the mount's transform moved by the muzzle offset.
//@ 0x004991fc
bool Weapon::onSimRenderQueryImage( SimRenderQueryImage *query )
{
   if( !timedEffectActive )
      return false;

   SimTime now = manager->getCurrentTime();
   SimRenderQueryImage *q = query;
   TSRenderContext *rc = q->renderContext;
   GFXSurface *surface = rc->getSurface();
   bool translucent = ( surface->getCaps() & GFX_DEVCAP_SUPPORTS_CONST_ALPHA ) || SimExplosion::SoftwareTranslucency;

   if( translucent && !typeDefinition->muzzleB[ 0 ] )
      return false;
   if( !translucent && !typeDefinition->muzzleA[ 0 ] )
      return false;

   if( !effectShapeChosen || translucent != renderImage.drawTranslucent )
   {
      if( translucent && !renderImage.translucentShape )
         loadShapeAndThreadByName( typeDefinition->muzzleB, &renderImage.translucentShape, &renderImage.translucentThread );
      else if( !translucent && !renderImage.nonTranslucentShape )
         loadShapeAndThreadByName( typeDefinition->muzzleA, &renderImage.nonTranslucentShape, &renderImage.nonTranslucentThread );

      renderImage.setTranslucent( translucent );
      effectDuration = renderImage.thread->getSequence().fDuration;
      effectShapeChosen = 1;
   }

   if( !timedEffectEnded )
   {
      renderImage.thread->SetPosition( 0.0f );
      effectTime = now;
      animationWindowEnd = now + effectDuration;
      timedEffectEnded = 1;
   }

   renderImage.transform = *mountRecord->getWorldTransform();
   renderImage.transform.preTranslate( typeDefinition->shots[ 0 ].offset );

   if( ( SimGame::isPlayback || timedEffectEnded ) && typeDefinition->muzzleFlag )
      renderImage.faceCamera( *rc, true );

   float delta = now - effectTime;
   effectTime = now;
   renderImage.thread->AdvanceTime( delta );
   renderImage.setSortValue( rc->getCamera() );

   query->image[ query->count++ ] = &renderImage;
   return true;
}


//@WRITTEN 0x0049941c Weapon::setMountOccupantAndNotify
void Weapon::setMountOccupantAndNotify( SSMount *mount )
{
   mountRecord = mount;
   if( mountRecord )
      initWeaponVisualsAndLight();
   else
      releaseWeaponVisualsAndLight();
   enabled = 0;
}


// Marks the weapon instanced (the kind-0x44 damage entry, no node pair).
//@WRITTEN 0x00499440 Weapon::markInstanced
void Weapon::markInstanced()
{
   instanced = 1;
}

// Sets ignoresMountAim. Nothing refers to it.
//@ 0x00499448
void Weapon::ignoreMountAim()
{
   ignoresMountAim = 1;
}


//@WRITTEN 0x00499450 Weapon::definitionDoesNotLandOnTerrain
bool Weapon::definitionDoesNotLandOnTerrain() const
{
   if( projectileDef->gatedByOwnerRange )
      return false;
   return true;
}


// Gated three ways at its head: a manager, a mount and not already done.
//@WRITTEN 0x00499468 Weapon::initWeaponVisualsAndLight
void Weapon::initWeaponVisualsAndLight()
{
   if( !manager || !mountRecord || visualsReady )
      return;

   // SimResource::get( manager ) (inc/simResource.h): findObject( SimResourceObjectId = 2 ), then
   // `p ? p->myMgr : 0`.
   ResourceManager *rm = SimResource::get( manager );

   animationThread = 0;

   if( instanced == 0 )
   {
      // Load the definition's model name, release the prior resource handle, store the new
      // locked handle and construct the typed 0x1f0 ESPluginInstance.
      shapeResource = rm->load( typeDefinition->modelName, true );
      shapeInstance = new ESPluginInstance( shapeResource, *rm );

      // Set and commit each detail level, then select level zero.
      for( Int32 detail = 0; detail < shapeResource->fDetails.size(); ++detail )
      {
         shapeInstance->setDetailLevel( detail );
         shapeInstance->commitDetailLevelAndUpdate();
      }
      shapeInstance->setDetailLevel( 0 );

      if( shapeInstance->getShape().fSequences.size() != 0 )
      {
         threadTriggered = 0;
         animationThread = shapeInstance->CreateThread();
         animationThread->SetSequence( 0, 0.0f, true );
         animationThread->setTimeScale( shapeInstance->getShape().getSequence( 0 ).fDuration /
                                        typeDefinition->refireDelay );
         animationThread->SetPosition( 0.0f );
         shapeInstance->animateRoot();
         shapeInstance->commitDetailLevelAndUpdate();
         shapeInstance->pushDetailLevelRecursive();
         shapeInstance->animateRoot();
         shapeInstance->commitDetailLevelAndUpdate();
         shapeInstance->popDetailLevelRecursive();
      }
   }

   if( typeDefinition->hasMuzzle )
   {
      timedEffectActive = 0;
      inSet8D = 0;
      effectShapeChosen = 0;
      light.setType( TS::Light::LightPoint );
      light.setIntensity( *(const ColorF *) typeDefinition->muzzleColour );
      light.setRange( typeDefinition->muzzleScale );
   }

   shortName = SimTagDictionary::getString( manager, (Int32) typeDefinition->shortNameTag );

   // Bind the shared definition. The original dereferences a missing record, and does not
   // substitute a launch speed.
   SSProjectileDefinitionRecord *definition =
      findProjectileDefinitionRecord( (Int32) typeDefinition->projectileId );
   projectileDef = definition;
   // Stable build: a weapon whose projectile definition is not loaded (modded weapons from a server just left)
   // gets no launch speed instead of a null dereference (memstar ExeFixes.cpp:1465, weaponSlotLoadFix).
   if( !definition )
   {
      projectileSpeed = 0.0f;
      applyDrop = false;
      visualsReady = 1;
      return;
   }
#line 279
   if( typeDefinition->hasChargeTime )
      projectileSpeed = (float) ( ( (long double) definition->muzzleSpeed +
                         definition->maxSpeed ) * 0.5L );
   else
      projectileSpeed = definition->muzzleSpeed;
   applyDrop = definition->appliesForce && !definition->suppressesForce;

   visualsReady = 1;
}


//@WRITTEN 0x00499750 Weapon::releaseWeaponVisualsAndLight
void Weapon::releaseWeaponVisualsAndLight()
{
   if( !visualsReady )
      return;

   if( instanced == 0 )
   {
      shapeResource.unlock();
      if( shapeInstance )
         delete (ESPluginInstance *) shapeInstance;
   }

   if( typeDefinition->hasMuzzle )
   {
      lightResource.unlock();
      if( renderImage.translucentShape )
         delete renderImage.translucentShape;
      if( renderImage.nonTranslucentShape )
         delete renderImage.nonTranslucentShape;
   }

   if( scaledInstanceOwner )
      scaledInstanceOwner->unlinkChild( this );
   scaledInstanceOwner       = 0;
   visualsReady = 0;
}


//@WRITTEN 0x0049980c Weapon::onAdd
bool Weapon::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   initWeaponVisualsAndLight();
   return true;
}


//@WRITTEN 0x0049982c Weapon::onRemove
void Weapon::onRemove()
{
   Parent::onRemove();
   if( inSet8D )
   {
      removeFromSet( (SimObjectId) 0xe );
      inSet8D = 0;
   }
}

//@WRITTEN 0x00499858 Weapon::Weapon
Weapon::Weapon( Int32 typeId )
   : SimObject()
{

   this->typeId = typeId;
   typeDefinition = findGlobalTypeById( this->typeId );
   callbackRegistered  = 0;
   visualsReady = 0;
   shapeInstance    = 0;
   mountRecord        = 0;
   nextFireTime     = 0.0f;
   projectileSpeed           = 0.0f;
   firedFlag           = 0;

   // No null test on the type record, as in the original: a type id the table does not hold faults here
   // on the original too (the callers pass ids from the loadout list).
   ammoCount = typeDefinition->startingAmmo;
   threadTriggered = timedEffectActive = inSet8D = 0;
   energyLevel      = 0.0f;
   shotPower   = 0.0f;
   ownerVehicleId    = 0;
   shortName         = 0;
   fireSfxHandle        = 0;
   scaledInstanceOwner       = 0;
   timedEffectEnded         = 0;
   burstShooter           = 0;
   instanced    = ( typeDefinition->modelName[ 0 ] == 0 );
   ignoresMountAim = !typeDefinition->generalOptionFlag;
   projectileDef         = 0;
   chargeStartTime       = 0.0f;
   ammoCapacity         = typeDefinition->ammoCapacity;
}


//@WRITTEN 0x004999c4 Weapon
Weapon::~Weapon()
{
   releaseWeaponVisualsAndLight();

   // The lightResource then shapeResource member destructors unlock a held handle through its own
   // manager; then the base destructor runs.
}

// The id of the first weapon type whose short-name tag matches, or 0 on a miss.  The mount
// records keep that tag (Turret::postComponentMountEvent turns it back into the id the
// WeaponArray event carries).
//@WRITTEN 0x00499a30 findWeaponIdByShortNameTag
Int32 findWeaponIdByShortNameTag( Int32 shortNameTag )
{
   for (Int32 i = 0; i < gSsWeaponTypes.size(); i++)
      if (gSsWeaponTypes[i]->shortNameTag == shortNameTag)
         return gSsWeaponTypes[i]->weaponId;
   return 0;
}

// A miss returns 0; the compare is a full signed 32-bit one, so a negative or out-of-range id is
// an ordinary miss.  The callers store the result without a null test.
//@WRITTEN 0x00499a6c findGlobalTypeById
SSWeaponTypeDefinition *findGlobalTypeById( Int32 typeId )
{
   for (Int32 i = 0; i < gSsWeaponTypes.size(); i++)      // 499a92/499a9a -- the count is the bound
      if (gSsWeaponTypes[i]->weaponId == typeId)
         return gSsWeaponTypes[i];                        // 499a8d -- the entry itself
   return 0;                                              // 499a9c -- a miss is 0, and that is original
}


static inline bool squareBelowEpsilon( float x )
{
   return x * x < 9.99999996e-13f;      // the bool materialised
}

//@WRITTEN 0x00499aa0 Weapon::energyFraction
float Weapon::energyFraction()
{
   const float perShot = typeDefinition->energyLimit;

   if( squareBelowEpsilon( perShot ) )
      return 0.0f;

   return energyLevel
          / typeDefinition->energyLimit;
}


//@WRITTEN 0x00499aec Weapon::setVehicleId
void Weapon::setVehicleId( Int32 id )
{
   ownerVehicleId = id;
}


static inline bool isClear( bool flag )
{
   return !flag;
}

// An energy weapon with a drain list registers its charge accumulator on it, with the type's
// capacity and recharge rate, and marks itself registered.
//@WRITTEN 0x00499af0 Weapon::registerMountCallbackEntry
void Weapon::registerMountCallbackEntry( Reactor *list )
{
   if( isClear( typeDefinition->usesAmmo ) && list )
   {
      list->addCallbackEntry( &energyLevel, 0,
                          typeDefinition->energyLimit, typeDefinition->energyExtra );
      callbackRegistered = 1;
   }
}


//@WRITTEN 0x00499b34 Weapon::removeMountCallbackEntry
void Weapon::removeMountCallbackEntry( Reactor *list )
{
   if( isClear( typeDefinition->usesAmmo ) && list )
      list->removeCallbackEntry( &energyLevel );
   callbackRegistered = 0;
}

//@WRITTEN 0x00499b64 Weapon::advanceOneShotAnimation
void Weapon::advanceOneShotAnimation()
{
   if (threadTriggered || timedEffectActive) {
      float now = manager->getCurrentTime();
      float delta = now - lastFireTime;
      lastFireTime = now;
      if (threadTriggered) {
         if (now >= nextFireTime) {
            animationThread->SetPosition(0.0f);
            threadTriggered = 0;
         } else {
            animationThread->AdvanceTime(delta);
         }
         shapeInstance->animateRoot();
         shapeInstance->commitDetailLevelAndUpdate();
      }
      if (now >= animationWindowEnd) {
         if (inSet8D) {
            removeFromSet(SimLightSetId);
            inSet8D = 0;
         }
         timedEffectActive = 0;
      }
   }
}

//@WRITTEN 0x00499c10 Weapon::isWeaponReadyToFire
bool Weapon::isWeaponReadyToFire()
{
   Weapon *w = this;
   if( w->enabled == 0 )
      return false;

   float now = w->getManager()->getCurrentTime();
   if( !( now >= w->nextFireTime ) )
      return false;

   SSWeaponTypeDefinition *type = w->typeDefinition;
   if( type->usesAmmo != 0 )
   {
      if( w->ammoCount <= 0 )
         return false;
      w->ammoCount -= type->ammoPerShot;
      w->ammoCount = ( w->ammoCount > 0 ) ? w->ammoCount : 0;
   }
   else
   {
      if( !( w->energyLevel >= 0.25f ) )
         return false;
      w->energyLevel = 0;
   }

   w->nextFireTime = now + w->typeDefinition->refireDelay;
   if( SS_VEH_ON_SERVER( w ) )
      w->nextFireTime -= 0.1f;
   return true;
}

//@WRITTEN 0x00499ce8 Weapon::startMountedEffectIfEnabled
bool Weapon::startMountedEffectIfEnabled()
{
   Weapon *w = this;
   // The Sfx calls are the engine's own members and the inline Sfx::Manager::PlayAt.
   if( !w->isWeaponReadyToFire() )
      return false;

   w->lastFireTime = w->getManager()->getCurrentTime();

   Int32 sound = w->typeDefinition->fireSound;
   if( sound != -1 )
   {
      Sfx::Manager *sfx =
         Sfx::Manager::find( w->getManager() );
      if( sfx )
      {
         if( sfx->selectHandle( w->fireSfxHandle ) )
         {
            sfx->stop();
            sfx->setTransform( *w->mountRecord->getWorldTransform(),
                               Vector3F( 0.0f, 0.0f, 0.0f ) );
            sfx->play();
         }
         else
            w->fireSfxHandle = Sfx::Manager::PlayAt( w->getManager(),
                                       (DWORD) w->typeDefinition->fireSound,
                                       *w->mountRecord->getWorldTransform(),
                                       Vector3F( 0.0f, 0.0f, 0.0f ) );
      }
   }

   if( w->animationThread != 0 )
      w->threadTriggered = 1;

   if( w->typeDefinition->hasMuzzle != 0 )
   {
      w->timedEffectActive = 1;
      w->timedEffectEnded = 0;
      w->animationWindowEnd = w->lastFireTime + 10.0f;
      if( ssWeaponDynamicLighting != 0 )
      {
         w->addToSet( (SimObjectId) 0xe );
         w->inSet8D = 1;
      }
   }

   w->firedFlag = 1;
   return true;
}

//@WRITTEN 0x00499e38 Weapon::startMountedEffect
bool Weapon::startMountedEffect()
{
   float now = getManager()->getCurrentTime();
   SSWeaponTypeDefinition *type = typeDefinition;
   if( type->usesAmmo != 0 )
   {
      ammoCount -= type->ammoPerShot;
      ammoCount = ( ammoCount > 0 ) ? ammoCount : 0;
   }
   else
      energyLevel = 0;

   if( !( now >= nextFireTime ) )
      return false;

   nextFireTime = now + typeDefinition->refireDelay;
   lastFireTime = now;

   Int32 sound = typeDefinition->fireSound;
   if( sound != -1 )
   {
      Sfx::Manager *sfx = Sfx::Manager::find( getManager() );
      if( sfx )
      {
         if( sfx->selectHandle( fireSfxHandle ) )
         {
            sfx->stop();
            sfx->setTransform( *mountRecord->getWorldTransform(),
                               Vector3F( 0.0f, 0.0f, 0.0f ) );
            sfx->play();
         }
         else
            fireSfxHandle = Sfx::Manager::PlayAt( getManager(),
                                       (DWORD) typeDefinition->fireSound,
                                       *mountRecord->getWorldTransform(),
                                       Vector3F( 0.0f, 0.0f, 0.0f ) );
      }
   }

   if( animationThread != 0 )
      threadTriggered = 1;

   if( typeDefinition->hasMuzzle != 0 )
   {
      timedEffectActive = 1;
      timedEffectEnded = 0;
      animationWindowEnd = lastFireTime + 10.0f;
      if( ssWeaponDynamicLighting != 0 )
      {
         addToSet( (SimObjectId) 0xe );
         inSet8D = 1;
      }
   }

   firedFlag = 1;
   return true;
}


inline bool Weapon::definitionSelectsAlternateLauncher() const
{
   return projectileDef->isBeam;
}

//@ 0x00499fe4
bool Weapon::fireProjectileFromMount( Vehicle *shooter, const Point3F *lead,
                                             SimObject *target, Int32 targetMode )
{
   if( !typeDefinition->usesAmmo )
      shotPower = energyFraction();
   if( !isWeaponReadyToFire() )
      return false;
   if( typeDefinition->shotCount > 1 )
   {
      burstShooter = shooter;
      if( lead )
      {
         burstLeadPoint = *lead;
         burstLeadPointRef = &burstLeadPoint;
      }
      else
         burstLeadPointRef = 0;
      burstTarget = target;
      burstTargetMode = targetMode;
      fireBurst();
   }
   else
   {
      TMat3F muzzle = *mountRecord->getWorldTransform();
      muzzle.preTranslate( typeDefinition->shots[ 0 ].offset );
      if( definitionSelectsAlternateLauncher() )
         computeMuzzlePointAndDirection( &muzzle, lead, target, shotPower );
      else
         spawnProjectile( &muzzle, shooter, lead, target, shotPower, targetMode );
   }
   return true;
}


// current time captured once; the type/count are re-read after each call.
//@ 0x0049a140
void Weapon::fireBurst()
{
   const float now = manager->getCurrentTime();
   for( Int32 index = 0; index < typeDefinition->shotCount; ++index )
   {
      if( typeDefinition->shots[ index ].delay == 0.0f )
         fireBurstShot( index );
      else
         SimMessageEvent::post( this, now + typeDefinition->shots[ index ].delay, index );
   }
}


// The original event's index is not bounded or clamped.
//@ 0x0049a224
void Weapon::fireBurstShot( Int32 index )
{
   TMat3F muzzle = *mountRecord->getWorldTransform();
   muzzle.preTranslate( typeDefinition->shots[ index ].offset );
   if( definitionSelectsAlternateLauncher() )
      computeMuzzlePointAndDirection( &muzzle, burstLeadPointRef, burstTarget, shotPower );
   else
      spawnProjectile( &muzzle, burstShooter, burstLeadPointRef, burstTarget, shotPower, burstTargetMode );
}


// Fires a beam from the muzzle: aimed at the lead point when there is one, else along the muzzle's
// forward row, and spawned in the mount's local space.
//@WRITTEN 0x0049a310 Weapon::computeMuzzlePointAndDirection
void Weapon::computeMuzzlePointAndDirection( const TMat3F *muzzle,
                                                     const Point3F *lead,
                                                     SimObject *target, float scale )
{
   Point3F direction;
   Point3F axis;
   Point3F localPoint;
   mountRecord->preTransform.getRow( 2, &axis );
   if( lead )
   {
      direction = *lead;
      direction -= muzzle->p;
      direction.normalize();
   }
   else
      muzzle->getRow( 1, &direction );
   TMat3F inverse = mountRecord->preTransform;
   inverse.inverse();
   m_mul( muzzle->p, inverse, &localPoint );
   ESBeam *beam = new ESBeam( typeDefinition->projectileId,
                                                     ownerVehicleId, localPoint,
                                                     direction, axis, target );
   // As in the original, null allocation skips construction but does not skip these operations.
   float beamScale = scale;
   beam->damageScale = beamScale;
   manager->addObject( beam );
}


//@WRITTEN 0x0049a648 Weapon::spawnProjectile
void Weapon::spawnProjectile( const TMat3F *muzzle, Vehicle *shooter,
                                      const Point3F *leadPoint, SimObject *target,
                                      float damageScale, Int32 targetMode )
{
   const Point3F &ownerVelocity = shooter->getLinearVelocity();
   Projectile *projectile;
   if( leadPoint && typeDefinition->chargeFlagD6 && !ignoresMountAim )
   {
      Point3F aimedVelocity = *leadPoint;
      aimedVelocity -= muzzle->p;
      aimedVelocity.normalize();
      aimedVelocity *= projectileSpeed;
      if( m_dot( aimedVelocity, ownerVelocity ) >= 0.0f )
         aimedVelocity += ownerVelocity;
      projectile = new Projectile(typeDefinition->projectileId,
                                           *muzzle, ownerVelocity, ownerVehicleId);
      if( (shooter->getType().mask() & SimVehicleObjectType) && shooter->vehicleDefinition->isArtillery )
      {
         projectile->latchArtilleryTracking( shooter );
      }
      projectile->applyHorizontalVelocityScale(aimedVelocity);
   }
   else
   {
      Point3F forward;
      muzzle->getRow( 1, &forward );
      if( m_dot( forward, ownerVelocity ) >= 0.0f )
         projectile = new Projectile(typeDefinition->projectileId,
                                              *muzzle, ownerVelocity, ownerVehicleId);
      else
         projectile = new Projectile(typeDefinition->projectileId,
                                              *muzzle, Point3F( 0.0f, 0.0f, 0.0f ), ownerVehicleId);
      if( (shooter->getType().mask() & SimVehicleObjectType) && shooter->vehicleDefinition->isArtillery )
      {
         projectile->latchArtilleryTracking( shooter );
      }
   }
   if( !typeDefinition->usesAmmo )
      projectile->setDamageScale( damageScale );
   if( target ) projectile->setTargetObject(target,targetMode);
   manager->addObject(projectile);
}

// where to aim so a shot from this weapon meets that target. It
// builds the relative position and velocity, solves a quadratic in flight time, takes the smaller
// non-negative root, and then optionally adds the ballistic drop. The target is a SimObject, a
// vehicle when its type word has the vehicle bit.
//@WRITTEN 0x0049a8d4 Weapon::solveInterceptPoint
bool Weapon::solveInterceptPoint( SimMovement *shooter, SimObject *target,
                              Point3F *out, float bias, Int32 mode )
{
   if( !target )
      return false;

   // A vehicle whose definition carries the flag answers through the arcing solver.
   if( shooter->getType() & SimVehicleObjectType )
   {
      if( ( (Vehicle *) shooter )->vehicleDefinition->isArtillery )
         return evaluateTargetRangeAndArc( shooter, target, out );
   }

   // Called for effect.
   if( scaledInstanceOwner )
      scaledInstanceOwner->integrateTimedValue();

   Point3F targetPos;
   Point3F targetVel;
   Point3F shooterVel;

   if( target->getType() & SimVehicleObjectType )
   {
      Vehicle *tv = (Vehicle *) target;
      Point3F local;
      tv->getRegionPoint( mode, &local );
      m_mul( local, tv->transform, &targetPos );
      targetVel = tv->lVelocity;
   }
   else
   {
      SSMountNodeQuery query;
      query.type = SS_QUERY_MOUNT_NODE;
      if( !target->processQuery( (SimQuery *) &query ) )
         return false;
      m_mul( query.nodePosition, query.tmat, &targetPos );
      targetVel = *(const Point3F *) query.linearVelocity;
   }

   float speed = targetVel.lenf();
   float scale = 1.0f;
   if( speed < 10.0f )
      scale = (float)( 0.1L * (long double) speed );

   float projSpeed = projectileSpeed < 1.0e8f ? projectileSpeed : 1.0e8f;

   targetPos -= shooter->transform.p;

   if( projectileDef->isBeam )
   {
      shooterVel.set( 0.0f, 0.0f, 0.0f );
   }
   else
   {
      shooterVel = shooter->lVelocity;
      targetVel -= shooterVel;
   }

   if( scaledInstanceOwner )
   {
      float range = targetPos.lenf();
      if( range > 300.0f )
         range = 300.0f;

      float push = targetPos.lenf() * 5.0f * 0.01f;
      push = scale * push;

      targetPos.x += scaledInstanceOwner->jitter[ 1 ] * push;
      targetPos.y += scaledInstanceOwner->jitter[ 2 ] * push;
      targetPos.z += scaledInstanceOwner->jitter[ 3 ] * push;
   }

   float a = m_dot( targetVel, targetVel ) - projSpeed * projSpeed;
   float b;
   float c;

   if( IsZero( bias ) )
   {
      b = m_dot( targetPos, targetVel ) * 2.0f;
      c = m_dot( targetPos, targetPos );
   }
   else
   {
      Point3F zero;
      zero.set( 0.0f, 0.0f, 0.0f );

      if( shooterVel == zero )
      {
         b = ( m_dot( targetPos, targetVel ) + m_dot( targetVel, targetVel ) * bias ) * 2.0f;
         c = m_dot( targetPos, targetPos ) + m_dot( targetVel, targetVel ) * ( bias * bias )
             + m_dot( targetVel, targetPos ) * ( 2.0f * bias );
      }
      else
      {
         b = ( m_dot( targetPos, targetVel )
               + ( m_dot( targetVel, targetVel ) - m_dot( targetVel, shooterVel ) ) * bias ) * 2.0f;
         c = m_dot( targetPos, targetPos )
             + ( ( m_dot( targetVel, targetVel ) - m_dot( targetVel, shooterVel ) * 2.0f )
                 + m_dot( shooterVel, shooterVel ) ) * ( bias * bias )
             + ( m_dot( targetVel, targetPos ) - m_dot( targetPos, shooterVel ) ) * ( 2.0f * bias );
      }
   }

   float disc = b * b - 4.0f * a * c;
   if( disc < 0.0f || a == 0.0f )
      return false;

   disc = m_sqrt( disc );
   float inv = 0.5f / a;
   float best = 1.0e20f;

   float t1 = ( -b + disc ) * inv;
   if( t1 >= 0.0f )
      best = t1;

   float t2 = ( -b - disc ) * inv;
   if( t2 >= 0.0f && t2 < best )
      best = t2;

   if( best > 1.0e10f )
      return false;

   if( scaledInstanceOwner )
      best += scaledInstanceOwner->jitter[ 0 ];

   *out = targetVel;
   *out *= best;
   *out += targetPos;
   *out += shooter->transform.p;

   if( applyDrop )
   {
      Point2F from( shooter->transform.p.x, shooter->transform.p.y );
      Point2F to( out->x, out->y );
      float flight = ( Point2F( from ) -= to ).len() / projectileSpeed;

      float gravityZ = ( (SimTerrain *) getManager()->findObject( SimTerrainId ) )
                          ->getContainerProperties().gravity.z;

      float drop = -0.5f * gravityZ * flight * flight;
      out->z = drop + out->z;
   }

   return true;
}


// The ballistic aim: solves for the launch angle that makes a shot at the muzzle speed reach the
// target's height and range under the terrain's gravity, and answers false when there is no real
// solution.
//@WRITTEN 0x0049b1dc Weapon::evaluateTargetRangeAndArc
bool Weapon::evaluateTargetRangeAndArc( SimMovement *shooter, SimObject *target, Point3F *out )
{
   const Point3F &vehiclePos = shooter->transform.p;
   const Point3F &targetPos = ( (SimMovement *) target )->transform.p;

   // The direction is held by reference to a local; `out` is written only at the end.
   Point3F dirStorage;
   Point3F &dir = dirStorage;

   // ssIcGravityZFromManager, expanded in place.
   float g;                                                                        // declared first
   SimObject *terrain = getManager()->findObject( SimTerrainId );
   g = ( (SimTerrain *) terrain )->getContainerProperties().gravity.z;
   const float dz = targetPos.z - vehiclePos.z;
   const float d2 = ( targetPos.x - vehiclePos.x ) * ( targetPos.x - vehiclePos.x )
                  + ( targetPos.y - vehiclePos.y ) * ( targetPos.y - vehiclePos.y );
   const float s2 = projectileSpeed * projectileSpeed;

   const float disc = ( dz * g + s2 ) * ( dz * g + s2 )
                    - ( dz * dz / d2 + 1.0f ) * g * g * d2;

   // A NaN takes the false return.
   if( disc < 0.0f )
      return false;

   const float k = 1.0f;
   float q = (float) ( ( sqrt( (double) disc ) * k + ( dz * g + s2 ) )
                       / ( ( dz * dz / d2 + 1.0f )
                           * 2.0f ) );


   if( q < 0.0f )
   {
      // Straight at the target.
      dir = targetPos - vehiclePos;
      dir.normalize();
   }
   else
   {
      float a = (float) sqrt( (double) ( ( s2 > q ) ? ( s2 - q ) : 0.0f ) );   // stable build: q can pass s2, sqrt of a negative
      q = (float) sqrt( (double) q );
      const float T = (float) ( sqrt( (double) d2 ) / q );

      // The two landing heights.
      const float hi = 0.5f * g * T * T + T * a - dz;
      const float lo = 0.5f * g * T * T - T * a - dz;

      // stdlib abs: the intrinsic, not the m_abs ternary.
      if( abs( (Int32) lo ) < abs( (Int32) hi ) )
         a = -1.0f * a;

      // The horizontal bearing: the full delta is built, then z is overwritten with zero before
      // the length.
      Point3F bearing = targetPos - vehiclePos;
      bearing.z = 0.0f;
      bearing.normalize();

      // bearing * q + (0,0,1) * a.
      dir = bearing * q + Point3F( 0.0f, 0.0f, 1.0f ) * a;
      dir.normalize();
   }

   // 1000 units out from the vehicle.
   *out = dir;
   *out *= 1000.0f;
   *out += vehiclePos;
   return true;
}

// The weapon definition's fire interval, which gatherPartStateForComponent divides among a group.
//@WRITTEN 0x0049b6c4 Weapon::fireInterval
float Weapon::fireInterval()
{
   Weapon *w = this;
   return w->typeDefinition->refireDelay;
}

// the mount's world transform.
//@WRITTEN 0x0049b6d0 Weapon::getMountWorldTransform
TMat3F *Weapon::getMountWorldTransform()
{
   return mountRecord->getWorldTransform();
}


// The scaled-instance random generator, defined here; the weapon module's static initialiser
// builds it first, then the weapon type table, then the event tag. It is a third Random object,
// apart from the two defined elsewhere.
Random ssScaledInstanceRandom;

// The weapon type table newWeapon appends to (declared in datPlugin.h); block size 5.
VectorPtr<SSWeaponTypeDefinition*> gSsWeaponTypes;

IMPLEMENT_PERSISTENT_TAGS( WeaponArrayMountEvent, FOURCC( 'W', 'A', 'M', 'E' ), WeaponArrayMountEventType );

// The base's read (its answer is not tested), the two values, and the stream's status decides the
// answer: Ok, or ReadError.
//@WRITTEN 0x0049b6e4 WeaponArrayMountEvent::read
Persistent::Base::Error WeaponArrayMountEvent::read( StreamIO &sio, int version, int user )
{
   SimEvent::read( sio, version, user );
   sio.read( &mountIndex );
   sio.read( &itemTypeId );
   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}


// the mirror, writing through by-value copies; 4 (WriteError) on a bad status.
//@WRITTEN 0x0049b740 WeaponArrayMountEvent::write
Persistent::Base::Error WeaponArrayMountEvent::write( StreamIO &sio, int version, int user )
{
   SimEvent::write( sio, version, user );
   sio.write( mountIndex );
   sio.write( itemTypeId );
   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}


// The sender's rep, found by the connection's id on the PlayerManager, names the addressee: its
// vehicle, when it has one, becomes the event's address.  Then the two values.  SimEvent::unpack
// is not called.
//@WRITTEN 0x0049b7a8 WeaponArrayMountEvent::unpack
void WeaponArrayMountEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   PlayerManager *pm = PlayerManager::get( manager );
   PlayerRep *rep = pm ? pm->findEntryById( ps->getId() ) : 0;
   SimObject *vehicle = rep ? rep->vehicle : 0;          // stable build: a stream with no player entry has no vehicle
   if( vehicle )
      address.set( vehicle );
   bstream->read( &mountIndex );
   bstream->read( &itemTypeId );
}


// the two dwords as raw 4-byte writes of local copies, no addressing.
//@WRITTEN 0x0049b840 WeaponArrayMountEvent::pack
void WeaponArrayMountEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->write( mountIndex );
   bstream->write( itemTypeId );
}

static inline double scaledInstanceSignedUnit( const float &amplitude )
{
   return (double) (UInt32) ssScaledInstanceRandom.getInt()
                       * SS_RANDOM_UNIT
                       * amplitude
                       + -1.0f;                   /* 0xbf800000 */
}

void Weapon::reparent( SSScaledInstanceRecord *newOwner )
{
   // Detach from the current owner: a no-op when that owner is mid-destroy; see
   // SSScaledInstanceRecord::unlinkChild.
   if( scaledInstanceOwner )
      scaledInstanceOwner->unlinkChild( this );

   // The stored value is the one tested and appended to.
   SSScaledInstanceRecord *owner = newOwner;
   scaledInstanceOwner = owner;
   if( owner )
      owner->appendChild( this );
}

void SSScaledInstanceRecord::init( SimManager *simManager, float newScale )
{
   manager = simManager;

   scale = newScale;

   // -1.0f twice, written before the jitter, as an integer store pair rather than through the x87.
   retargetTime = -1.0f;
   lastTime = -1.0f;

   jitter[ 0 ] = (float) ( scaledInstanceSignedUnit( 2.0f ) * ( 1.0f - scale ) );
   jitter[ 1 ] = (float) ( scaledInstanceSignedUnit( 2.0f ) * ( 1.0f - scale ) );
   jitter[ 2 ] = (float) ( scaledInstanceSignedUnit( 2.0f ) * ( 1.0f - scale ) );
   jitter[ 3 ] = (float) ( scaledInstanceSignedUnit( 2.0f ) * ( 1.0f - scale ) );

   rate[ 1 ] = rate[ 2 ] = rate[ 3 ] = rate[ 0 ] = 0.0f;
}


inline float SSScaledInstanceRecord::drawFreshRate() const
{
   const float two = 2.0f;
   return (float) ( ( (long double) ssScaledInstanceRandom.getInt() * 2.3283064e-10f * two + -1.0f )
                    * ( 1.0f - scale ) );
}

static inline bool lengthNegligible( float length )
{
   return length * length < 9.99999996e-13f;
}

//@WRITTEN 0x0049b9e0 SSScaledInstanceRecord::integrateTimedValue
void SSScaledInstanceRecord::integrateTimedValue()
{
   const float now = manager->getCurrentTime();

   // A NaN takes the else.
   float dt;
   if( now > retargetTime )
      dt = retargetTime - lastTime;
   else
      dt = manager->getCurrentTime() - lastTime;

   // rate * dt + value, four times, in channel order.
   jitter[ 0 ] = rate[ 0 ] * dt + jitter[ 0 ];
   jitter[ 1 ] = rate[ 1 ] * dt + jitter[ 1 ];
   jitter[ 2 ] = rate[ 2 ] * dt + jitter[ 2 ];
   jitter[ 3 ] = rate[ 3 ] * dt + jitter[ 3 ];

   // The same test again, not a cached result.
   if( now > retargetTime )
   {
      rate[ 0 ] = drawFreshRate();
      rate[ 1 ] = drawFreshRate();
      rate[ 2 ] = drawFreshRate();
      rate[ 3 ] = drawFreshRate();

      // getInt(), then m_muludiv32, 0..5 inclusive. Written as
      // getInt( min, max ): its `range` register local keeps 5 in a register (a literal 5 folds away).
      switch( ssScaledInstanceRandom.getInt( 0, 5 ) )
      {
         case 0: rate[ 1 ] = -1.0f; break;
         case 1: rate[ 1 ] =  1.0f; break;
         case 2: rate[ 2 ] = -1.0f; break;
         case 3: rate[ 2 ] =  1.0f; break;
         case 4: rate[ 3 ] = -1.0f; break;
         case 5: rate[ 3 ] =  1.0f; break;
      }

      // rate - value.
      rate[ 0 ] -= jitter[ 0 ];
      rate[ 1 ] -= jitter[ 1 ];
      rate[ 2 ] -= jitter[ 2 ];
      rate[ 3 ] -= jitter[ 3 ];

      // The length of channels 1..3 only, through sqrtf; the square sum is rounded
      // to a float first. len is declared first because the original frame puts it below the
      // square sum.
      float len;
      const float sq = rate[ 1 ] * rate[ 1 ] + rate[ 2 ] * rate[ 2 ]
                     + rate[ 3 ] * rate[ 3 ];
      len = m_sqrt( sq );

      // The interval: 4/3 of the length.
      const float span = (float) ( ( 4.0L / 3.0L ) * len );

      // A NaN takes the 0.0 arm.
      const float inv = lengthNegligible( span ) ? 0.0f : 1.0f / span;

      rate[ 0 ] = inv * rate[ 0 ];
      rate[ 1 ] = inv * rate[ 1 ];
      rate[ 2 ] = inv * rate[ 2 ];
      rate[ 3 ] = inv * rate[ 3 ];

      retargetTime = now + span;
   }

   lastTime = now;
}


void SSScaledInstanceRecord::appendChild( Weapon *child )
{
   children.push_back( child );
}

//@WRITTEN 0x0049bce8 SSScaledInstanceRecord::unlinkChild
void SSScaledInstanceRecord::unlinkChild( Weapon *child )
{
   if( unlinkLock )
      return;

   // The count is re-read every iteration, as the original loop does.
   for( Int32 i = 0; i < children.size(); ++i )
   {
      // First match wins; a child appearing twice would leave the second copy behind, as in the original.
      if( children[ i ] != child )
         continue;

      children.erase( i );
      return;
   }

}

//@ 0x0049bd40
SSScaledInstanceRecord::~SSScaledInstanceRecord()
{
   // The lock, before the walk.
   unlinkLock = 1;

   // Detach every child: the second argument is a null owner.
   for( Int32 i = 0; i < children.size(); i++ )
      children[ i ]->reparent( 0 );
}
