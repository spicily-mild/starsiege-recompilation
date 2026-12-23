//
// ssWeaponArray.cpp -- the Starsiege vehicle weapon-mount runtime.
//
// The mounts of a vehicle and the array that owns them: construction, the mounted items,
// the aim and world transforms, firing groups, cooldowns and the network events.
#include <ssSubsystemQueries.h>
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include <ssCampaignSquadState.h>

#include <weaponArrayMountEvent.h>
// TMat3F, SSMount and SSMount::getWorldTransform arrive through this header; m_mat3.h and m_mul.h
// do not compile standalone and are not included directly.
#include <ssHercQuery.h>
#include <simGame.h>
#include <ssScaledInstance.h>
#include <inspect.h>
#include <projectile.h>
#include <ssVehicleClass.h>
#include <vehicleRenderImage.h>
#include <weaponArray.h>

// The Weapon module's (ssWeapon.cpp) entry points this module calls.
enum { AmmoShortFormLimit = 0x80 };

// The group record: inc/ssWeaponArray.h's, with the original cooldown's by-value float store.
class SSSNGroup : public SSWeaponGroupSlots
{
public:
   void setReadyTime( float t ) { readyTime = t; }
};

// The array clock ( the manager's current time ), as a macro: an inline taking `void *` copies its argument.
#define SS_SN_ARRAY_NOW( wa )   ( (wa)->getManager()->getCurrentTime() )

static void updateWeaponGroupCooldown( WeaponArray *weaponArray );
static Int32 selectEarliestReadyWeapon( WeaponArray *weaponArray, bool allowCharging );

class Vehicle;

// Binds a mount to its shape node: looks the node up by the mount's node name in the instance's
// shape and keeps the instance.
//@WRITTEN 0x004959dc bindMountToShapeNode
static void bindMountToShapeNode( HardPoint *rec, ESShapeInstance *instance )
{
   rec->mount.nodeIndex = instance->getShape().findNode( rec->mount.nodeName );
   rec->mount.shape = instance;
}


//@WRITTEN 0x004959f8 SSMount::advanceBoundAnimation
void SSMount::advanceBoundAnimation()
{
   if (nodeIndex != -1 && shippedWeapon)
      shippedWeapon->advanceOneShotAnimation();
}


namespace {
enum MountAimOrientation {
   PitchThenYaw = 0,
   ReversePitchThenReverseYaw = 1,
   ReverseYawThenPitch = 2,
   YawThenReversePitch = 3,
   AlternatePitchThenYaw = 4
};
}

//@WRITTEN 0x00495a14 SSMount::updateTransformAndAnimation
void SSMount::updateTransformAndAnimation( const EulerF *angles,
                                          const TMat3F *transform, bool force )
{
   if( nodeIndex == -1 || !shippedWeapon )
      return;

   preTransform = *transform;
   bool withinLimits = true;
   postTransform.identity();
   if( !shippedWeapon->ignoresMountAim )
   {
      // 1.004 lets an aim a millionth of a radian past a limit count as
      // within it (the original compares against the limit +/- 1e-6f)
      float pitch = angles->x;
#if STARSIEGE_VERSION >= 1004
      if( pitch > descriptor->maximumAimAngles[0] + 0.000001f )
#else
      if( pitch > descriptor->maximumAimAngles[0] )
#endif
      {
         pitch = descriptor->maximumAimAngles[0];
         withinLimits = false;
      }
#if STARSIEGE_VERSION >= 1004
      else if( pitch < descriptor->minimumAimAngles[0] - 0.000001f )
#else
      else if( pitch < descriptor->minimumAimAngles[0] )
#endif
      {
         pitch = descriptor->minimumAimAngles[0];
         withinLimits = false;
      }
      float yaw = angles->z;
#if STARSIEGE_VERSION >= 1004
      if( yaw > descriptor->maximumAimAngles[2] + 0.000001f )
#else
      if( yaw > descriptor->maximumAimAngles[2] )
#endif
      {
         yaw = descriptor->maximumAimAngles[2];
         withinLimits = false;
      }
#if STARSIEGE_VERSION >= 1004
      else if( yaw < descriptor->minimumAimAngles[2] - 0.000001f )
#else
      else if( yaw < descriptor->minimumAimAngles[2] )
#endif
      {
         yaw = descriptor->minimumAimAngles[2];
         withinLimits = false;
      }
      switch( descriptor->restAngleKind )
      {
         case PitchThenYaw:
         case AlternatePitchThenYaw:
            postTransform.postRotateX( pitch );
            postTransform.postRotateZ( yaw );
            break;
         case ReversePitchThenReverseYaw:
            postTransform.postRotateX( -pitch );
            postTransform.postRotateZ( -yaw );
            break;
         case ReverseYawThenPitch:
            postTransform.postRotateZ( -pitch );
            postTransform.postRotateX( yaw );
            break;
         case YawThenReversePitch:
            postTransform.postRotateZ( pitch );
            postTransform.postRotateX( -yaw );
            break;
      }
   }
   if( !shippedWeapon->instanced )
   {
      TMat3F placed = postTransform;
      shippedWeapon->shapeInstance->pluginTransform = placed;
   }
   bool on = withinLimits || force;
   shippedWeapon->enabled = on;
   dirty = true;
   shippedWeapon->advanceOneShotAnimation();
}


// A mount's rest orientation, from its kind. Only the Y component is ever non-zero, so these are
// yaw settings: face backwards, left, right, or forward.
//@ 0x004963dc
EulerF SSMount::getMountRestAngles()
{
   switch( descriptor->restAngleKind )
   {
      case RestBackward:  return EulerF( 0.0f, (float) M_PI, 0.0f );      // face backwards
      case RestLeft:  return EulerF( 0.0f, -SS_DEGREES( 90.0 ), 0.0f );      // face left
      case RestRight:  return EulerF( 0.0f, SS_DEGREES( 90.0 ), 0.0f );       // face right
      default: return EulerF( 0.0f, 0.0f, 0.0f );              // face forward
   }
}


// A mount's rest transform: its rest angles plus the descriptor's position offset.
//@WRITTEN 0x00496440 mountBuildRestTransform
static TMat3F mountBuildRestTransform( SSMount *mount )
{
   TMat3F transform;
   EulerF angles = mount->getMountRestAngles();
   transform.set( angles, Point3F( 0.0f, 0.0f, 0.0f ) );
   transform.postTranslate( *(const Point3F *) mount->descriptor->positionOffset );
   return transform;
}


// A mount's world transform: the rest pose, the shape node's transform, the shape's root delta,
// the pre-transform and the post-transform multiplied in that order. Cached in the mount; the
// cached one is returned untouched while the dirty flag is clear.
//@ 0x004964ec
TMat3F *SSMount::getWorldTransform()
{
   if( dirty )
   {
      dirty = 0;

      TMat3F A;
      EulerF angles = getMountRestAngles();
      Point3F zero;
      TMat3F C, D, E;

      zero.set( 0.0f, 0.0f, 0.0f );
      A.set( angles, zero );

      const float *offset = descriptor->positionOffset;
      A.p.x += offset[ 0 ];
      A.p.y += offset[ 1 ];
      A.p.z += offset[ 2 ];
      A.flags |= 2;

      ( (TS::ShapeInstance *) shape )->animateDetail( 0 );

      TMat3F B = ( (TS::ShapeInstance *) shape )->getTransform( nodeIndex < 0 ? 0 : nodeIndex );   // stable build: a node the shape lacks = its root

      m_mul( A, B, &C );
      m_mul( C, ( (TS::ShapeInstance *) shape )->fRootDeltaTransform, &D );
      m_mul( D, preTransform, &E );
      m_mul( postTransform, E, &world );

      world.flags = 3;
   }

   return &world;
}


// The weapon-slot constructor: constructs the collision image first, clears the mount's
// descriptor, weapon and shape, sets the node name empty and the transform dirty, and sets the
// three matrices to identity. The mount's nodeIndex is never assigned (it keeps whatever the
// storage held) and SSMount::getWorldTransform uses it later.
//@ 0x00496664
HardPoint::HardPoint()
{
   // The collision image member's inline constructor runs before the body.
   mount.descriptor = 0;

   // An inlined strcpy of the empty string (not the "head0" default of resolveNodeName).
   strcpy( mount.nodeName, "" );

   mount.dirty    = 1;
   mount.shippedWeapon = 0;
   mount.shape     = 0;

   mount.preTransform.identity();
   mount.postTransform.identity();
   mount.world.identity();
}


// The by-pointer BitSet32 test the mount code inlines.
static inline UInt32 typeBits( const BitSet32 *bits )
{
   const BitSet32 value = *bits;
   return value.mask();
}

//@WRITTEN 0x00496780 setMountedItem
static bool setMountedItem( HardPoint *slot, Weapon *w, Weapon **out,
                                bool isServer, SimObject *obj )
{
   if( w && w->typeDefinition->sizeClass > slot->mount.descriptor->sizeClass )
      return false;

   // No object, or one whose type word has bit 0x200 set.
   const bool typeOk = !obj || ( typeBits( &obj->type ) & 0x200 );

   if( w && !gCampaignRoster.saveGameLoaded && isServer && typeOk )
   {
      const Int32 id = w->typeDefinition->weaponId;
      if( id < 100 && id != slot->mount.descriptor->special )
         return false;
      if( w->typeDefinition->sizeClass > slot->mount.descriptor->sizeClass )
         return false;
   }

   if( slot->mount.shippedWeapon )
   {
      if( slot->mount.shape && !slot->mount.shippedWeapon->instanced )
         slot->mount.shape->detachPluginFromNodes( slot->mount.nodeName, slot->mount.shippedWeapon->shapeInstance );
      slot->mount.shippedWeapon->setMountOccupantAndNotify( 0 );
   }

   *out = slot->mount.shippedWeapon;
   Weapon *incoming = w;
   slot->mount.shippedWeapon = incoming;
   if( incoming )
      incoming->setMountOccupantAndNotify( &slot->mount );

   Weapon *cur = slot->mount.shippedWeapon;
   if( cur && cur->instanced == 0 )
   {
      ESShapeInstance *parentShape = slot->mount.shape;
      if( parentShape ) {
         TMat3F transform = mountBuildRestTransform( &slot->mount );
         parentShape->attachPluginToNodes( slot->mount.nodeName, cur->shapeInstance, transform );
      }
      ESPluginInstance *shape = slot->mount.shippedWeapon->shapeInstance;
      slot->image.shapeInst = shape;
      // The collision detail is the instance's "coll0" detail level.
      slot->image.collisionDetail = shape->getShape().findDetail( "coll0" );
   }
   else
   {
      slot->image.shapeInst = 0;
      slot->image.collisionDetail = -1;
   }
   return true;
}


//@WRITTEN 0x004968f0 HardPoint::mountedItemStateByte
UInt8 HardPoint::mountedItemStateByte() const
{
   if( mount.shippedWeapon )
      return (UInt8) mount.shippedWeapon->typeId;
   return 0;
}


//@WRITTEN 0x00496904 SSMount::resolveNodeName
void SSMount::resolveNodeName( const HardPointDefinition *def )
{
   // Stored first and unconditionally: a mount with a nameless descriptor is still a bound mount.
   descriptor = def;

   if( strlen( descriptor->nodeName ) )
   {
      // The copy is unbounded, as in the original: a name of 36 or more characters runs past nodeName
      // and over the descriptor pointer stored above.
      strcpy( nodeName, descriptor->nodeName );
   }
   else
   {
      // The default node name is "head0".
      strcpy( nodeName, SS_MOUNT_DEFAULT_NODE_NAME );
   }
}


// True when the mount exists and its weapon is ready (enabled and its time has come; a NaN
// clock reads as not ready). A mount record is 312 bytes.
//@WRITTEN 0x00496958 WeaponArray::isMountReloadComplete
bool WeaponArray::isMountReloadComplete( Int32 mount )
{
   WeaponArray *wa = this;
   if( mount >= wa->mounts.size() )
      return false;
   Weapon *w = wa->mounts[ mount ].mount.shippedWeapon;
   return w && w->ready();
}


// True when the clock is past the current group's ready time (a NaN reads as not ready).
//@WRITTEN 0x004969ac WeaponArray::isCurrentWeaponGroupReady
bool WeaponArray::isCurrentWeaponGroupReady()
{
   WeaponArray *wa = this;
   SSWeaponGroup *g = wa->getWeaponGroup( wa->currentGroup );
   return SS_SN_ARRAY_NOW( wa ) > g->readyTime;
}


// Fires a mount's weapon if it is ready and, for a charging type, charged. Returns whether it
// fired; a charge-timed type restarts its charge clock.
//@WRITTEN 0x004969d8 WeaponArray::fireMountIfReady
bool WeaponArray::fireMountIfReady( Int32 mount, void *vehicle,
                           const Point3F *aim, void *target, Int32 mode )
{
   WeaponArray *wa = this;
   if( mount >= wa->mounts.size() )
      return false;
   Weapon *w = wa->mounts[ mount ].mount.shippedWeapon;
   if( !w )
      return false;

   // Unless the array's allowUnchargedFire override is up, a charging weapon must be charged.
   if( !wa->allowUnchargedFire && w->typeDefinition->hasChargeTime )
   {
      if( !w->charged() )
         return false;
   }

   // A charging weapon that is not charged fires without a target (reachable only through the
   // allowUnchargedFire override).
   if( w->typeDefinition->hasChargeTime && !w->charged() )
      target = 0;

   if( !w->fireProjectileFromMount( (Vehicle *) vehicle, aim,
                                                            (SimObject *) target, mode ) )
      return false;

   if( w->typeDefinition->hasChargeTime )
      w->chargeStartTime = w->getManager()->getCurrentTime();
   return true;
}


//@WRITTEN 0x00496ae0 WeaponArray::requestMountFire
bool WeaponArray::requestMountFire( Int32 mount, UInt8 force )
{
   WeaponArray *wa = this;
   if( mount >= wa->mounts.size() || mount < 0 )
      return false;
   Weapon *w = wa->mounts[ mount ].mount.shippedWeapon;
   // One condition: the empty mount and a failed charge gate share the false exit; the
   // allowUnchargedFire override and a non-charging type skip the gate.
   if( !w || ( !wa->allowUnchargedFire && w->typeDefinition->hasChargeTime &&
               !( w->charged() && force ) ) )
      return false;

   if( !w->startMountedEffectIfEnabled() )
      return false;

   wa->fireRequestMask |= (UInt8)( 1 << mount );

   if( w->typeDefinition->hasChargeTime )
      w->chargeStartTime = w->getManager()->getCurrentTime();
   return true;
}


// Starts a mount's weapon effect; refuses an index out of range, an empty mount or a failed
// start. A charge-timed type restarts its charge clock.
//@WRITTEN 0x00496ba4 WeaponArray::startMountedWeaponEffect
bool WeaponArray::startMountedWeaponEffect( Int32 mount )
{
   if( mount >= mounts.size() || mount < 0 )
      return false;

   Weapon *w = mounts[ mount ].mount.shippedWeapon;
   if( !w )
      return false;

   if( !w->startMountedEffect() )
      return false;

   if( w->typeDefinition->hasChargeTime )
      w->chargeStartTime = w->getManager()->getCurrentTime();
   return true;
}


// Fires the current weapon group once it is ready; the group's mode picks the arm:
//     0  ripple   -- try the selected mount, then walk the occupied slots until one takes or
//                    the walk comes back round; on success recompute the cooldown and reselect
//     1  salvo    -- request every member mount, forced
//     2  single   -- request the selected mount, forced
// allowUnchargedFire is cleared by the ripple arm and set by the other two, before any request.
//@WRITTEN 0x00496c00 WeaponArray::fireCurrentWeaponGroup
void WeaponArray::fireCurrentWeaponGroup( bool haveTarget )
{
   if( !isCurrentWeaponGroupReady() )
      return;

   SSWeaponGroupSlots *g = getWeaponGroup( currentGroup );
   Int32 mode = g->skipCooldown;
   Int32 sel = g->getSelected();
   Int32 i;
   if( !g->getSlot( sel ) )
      return;

   // The arms are in source order 2, 0, 1.
   switch( mode )
   {
   case SSWeaponGroup::FireSingle:
      allowUnchargedFire = 1;
      requestMountFire( sel, 1 );
      break;

   case SSWeaponGroup::FireRipple:
   {
      allowUnchargedFire = 0;
      if( requestMountFire( sel, haveTarget ) )
      {
         updateWeaponGroupCooldown( this );
         selectEarliestReadyWeapon( this, haveTarget );
         break;
      }
      for( i = g->selectNextOccupied(); i != sel; i = g->selectNextOccupied() )
      {
         if( requestMountFire( i, haveTarget ) )
         {
            updateWeaponGroupCooldown( this );
            selectEarliestReadyWeapon( this, haveTarget );
            break;
         }
      }
      break;
   }

   case SSWeaponGroup::FireSalvo:
   {
      allowUnchargedFire = 1;
      for( i = 0; i < mounts.size(); i++ )
         if( g->getSlot( i ) )
            requestMountFire( i, 1 );
      break;
   }
   }
}


// Creates the damage component of a mounted weapon: its hit points come from the hard point's
// damage when that is positive, else from the weapon type's value.
//@WRITTEN 0x00496d08 WeaponArray::damageCreateWeaponMountNode
void __fastcall WeaponArray::damageCreateWeaponMountNode( Int32 mount,
                                               Weapon *weapon )
{
   if( !weapon->instanced )
      damageEC->appendShapeNodePair( mount + 1, weapon->shapeInstance );

   Damage::Component *e = new Damage::Component;
   if( weapon->instanced )
      e->key = 0x44;
   else
      e->key = SS_DAMAGE_KEY_WEAPON;
   HardPoint *slot = &mounts[ mount ];
   e->code = mount + 0x38;
   e->linkedCode = ( (HardPointDefinition *) slot->mount.descriptor )->mountCode;
   e->linkedIndex = Damage::Component::NoLinkedIndex;
   e->tag = weapon->typeDefinition->longNameTag;
   if( ( (HardPointDefinition *) slot->mount.descriptor )->damage > 0.0f )
   {
      e->maxHits = e->curHits = ( (HardPointDefinition *) slot->mount.descriptor )->damage;
   }
   else
   {
      e->maxHits = e->curHits = weapon->typeDefinition->valueCC;
   }
   damageEC->linkShapeNode( e );
}


// Whether the array lives in the server's manager. A macro, so it is written inline at each
// site with no null test on the game.
#define ssWaIsServer( wa ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == ( (SimObject *) ( wa ) )->getManager() )

static const Int32 SS_WA_HARD_POINT_KIND_INSTANCED = 4;   // restAngleKind 4: the mount takes an instanced weapon
static inline bool hardPointInstanced( const HardPoint &slot ) { return slot.mount.descriptor->restAngleKind == SS_WA_HARD_POINT_KIND_INSTANCED; }

// Mounts the weapons a loadout list names. list = { count byte, type ids }; one pass per mount up
// to min( count, mount count ). A changed mount gets a new weapon or none, the old one is removed
// with its damage entry, and a failed mount is reported on the console.
//@WRITTEN 0x00496e18 WeaponArray::applyWeaponLoadout
void WeaponArray::applyWeaponLoadout( const UInt8 *list )
{
   // The owner vehicle, if the object found has the vehicle type bit.
   SimObject *obj     = getManager()->findObject( ownerVehicleId );
   Vehicle *vehicle = 0;
   if( obj && ( (UInt32) obj->getType() & SimVehicleObjectType ) )
      vehicle = (Vehicle *) obj;

   // The bound is re-read per pass.
   for( Int32 i = 0;
        i < ( ( (Int32) list[ 0 ] < mounts.size() ) ? (Int32) list[ 0 ] : mounts.size() );
        i++ )
   {

      if( mounts[ i ].mountedItemStateByte() == list[ i + 1 ] )
         continue;

      Weapon *w = 0;
      if( list[ i + 1 ] )
      {
         w = new Weapon( list[ i + 1 ] );
         if( hardPointInstanced( mounts[ i ] ) )
            w->markInstanced();
         getManager()->addObject( w );
         w->setVehicleId( ownerVehicleId );
         w->registerMountCallbackEntry( subsystemStateBlock );
         w->reparent( scaledInstanceRecord );
      }

      const bool isServer = ssWaIsServer( this );
      Weapon *old;                                   // written by setMountedItem on its true paths only
      if( setMountedItem( &mounts[ i ], w, &old, isServer, obj ) )
      {
         if( old )
         {
            SimSet::removeObject( old );
            old->removeMountCallbackEntry( subsystemStateBlock );
            old->setVehicleId( 0 );
            getManager()->deleteObject( old );
            // The mount's damage entry and its region go with the weapon, so a ghost keeps no
            // region for a weapon the server has shed.
            if( damageEC )
               damageEC->removeEntryByCode( i + 0x38 );
         }
         if( w )
         {
            addObject( w );
            w->setVehicleId( ownerVehicleId );
            w->registerMountCallbackEntry( subsystemStateBlock );
            if( damageEC )
               damageCreateWeaponMountNode( i, w );
            if( ammoMultiplier != 1 )
               scaleMountAmmoCapacity( ammoMultiplier, w );
            if( !ssWaIsServer( this ) )
            {
               // The client arm: the vehicle is looked up again (no null test) and, when its cloak
               // bit is set, the render image's material override is cleared.
               SimObject *o2 = getManager()->findObject( ownerVehicleId );
               if( ( o2->getType() & SimVehicleObjectType )
                   && ( (Vehicle *) o2 )->cloakBitSet() )
               {
                  VehicleRenderImage *image = ( (Vehicle *) o2 )->clientRenderImage;
                  image->clearMaterialOverrideActive();
               }
            }
         }
         // The unmount notice: an item came off, none went on, and the vehicle is this client's
         // own; post message 5 to the vehicle.
         if( old && !w && vehicle && vehicle->isLocallyOwned() )
         {
            SimMessageEvent::post( vehicle, 5 );
         }
      }
      else if( w )
      {
         w->removeMountCallbackEntry( subsystemStateBlock );
         w->setVehicleId( 0 );
         Console->printf( "Can't mount %s on this hard point of %s",
                          SimTagDictionary::getString( w->typeDefinition->longNameTag ),
                          obj->getName() );
         getManager()->deleteObject( w );
      }
   }

   if( vehicle )
      vehicle->getVehicleDefinition();
}


// The mount summary on the wire: the count byte, then each slot's state byte.
//@WRITTEN 0x00497194 WeaponArray::packMountStateBytesWithCount
void WeaponArray::packMountStateBytesWithCount( UInt8 *buf )
{
   buf[ 0 ] = (UInt8) mounts.size();
   for( Int32 i = 0; i < mounts.size(); i++ )
      buf[ i + 1 ] = mounts[ i ].mountedItemStateByte();
}


// The number of Weapon objects the array has in its set (SimSet::size()), not the mount count.
// Callers compare it against the mount count and test it against zero for a flag bit.
//@WRITTEN 0x004971cc WeaponArray::weaponCount
Int32 WeaponArray::weaponCount()
{
   return size();
}


// Per mount with an item whose type uses ammo: the ammo count in 15 bits when >= 0x80, else 7,
// each behind a flag bit. Reader: unpackPartDamageValues.
//@WRITTEN 0x004971d0 WeaponArray::packPartDamageValues
void WeaponArray::packPartDamageValues( BitStream *bs ) const
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      const Weapon *item = ( mounts.address() + i )->mount.shippedWeapon;
      if( !item )
         continue;
      if( !item->typeDefinition->usesAmmo )
         continue;
      const Int32 ammo = item->ammoCount;
      if( bs->writeFlag( ammo >= AmmoShortFormLimit ) )
         bs->writeInt( ammo, 15 );
      else
         bs->writeInt( ammo, 7 );
   }
}


// Reads what packPartDamageValues wrote: per mount holding an item whose type uses ammo, the
// ammo count as a flag bit and then 15 bits or 7. An array with no items reads nothing.
//@WRITTEN 0x00497250 WeaponArray::unpackPartDamageValues
void WeaponArray::unpackPartDamageValues( BitStream *bs )
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      Weapon *item = mounts[ i ].mount.shippedWeapon;
      if( !item )
         continue;
      if( !item->typeDefinition->usesAmmo )
         continue;
      if( bs->readFlag() )
         item->ammoCount = bs->readInt( 15 );
      else
         item->ammoCount = bs->readInt( 7 );
   }
}


// The part-type walks. Two modes: the mounted items' type records, or the inline id list (a
// count byte, then the ids; id 0 skipped) looked up through findGlobalTypeById. Neither
// mode gives 0.
//
// The float sum of the types' mass.
//@WRITTEN 0x004972fc WeaponArray::sumPartMass
float WeaponArray::sumPartMass()
{
   float sum = 0;
   if( mountRecordsLoaded )
   {
      for( Int32 i = 0; i < mounts.size(); i++ )
      {
         Weapon *w = itemAt( i );
         if( w )
            sum += w->typeDefinition->mass;
      }
   }
   else if( hasTypeListFC )
   {
      const UInt8 *list = typeList.bytes;
      Int32 i = 0;
      const UInt8 *id   = list + 1;
      for( ; i < list[ 0 ]; i++, id++ )
         if( *id )
         {
            SSWeaponTypeDefinition *t = findGlobalTypeById( *id );
            if( t )
               sum += t->mass;
         }
   }
   return sum;
}


// The same walk, summing the types' combat value.
//@WRITTEN 0x00497394 WeaponArray::sumPartCombatValue
float WeaponArray::sumPartCombatValue()
{
   float sum = 0;
   if( mountRecordsLoaded )
   {
      for( Int32 i = 0; i < mounts.size(); i++ )
      {
         Weapon *w = itemAt( i );
         if( w )
            sum += w->typeDefinition->combatValue;
      }
   }
   else if( hasTypeListFC )
   {
      const UInt8 *list = typeList.bytes;
      Int32 i = 0;
      const UInt8 *id   = list + 1;
      for( ; i < list[ 0 ]; i++, id++ )
         if( *id )
         {
            SSWeaponTypeDefinition *t = findGlobalTypeById( *id );
            if( t )
               sum += t->combatValue;
         }
   }
   return sum;
}


// The maximum the walk below keeps, selected by reference: the second operand when the first is
// smaller.
static inline const Int32 &maxRef( const Int32 &a, const Int32 &b )
{
   return ( a < b ) ? b : a;
}

// The maximum tech level of the types, from 0. The mount mode takes max( value, best ), the list
// mode max( best, value ) and looks the id up twice, once to test it and once to read it.
//@WRITTEN 0x0049742c WeaponArray::maxPartTypeTechLevel
Int32 WeaponArray::maxPartTypeTechLevel()
{
   Int32 best = 0;
   if( mountRecordsLoaded )
   {
      for( Int32 i = 0; i < mounts.size(); i++ )
      {
         Weapon *w = itemAt( i );
         if( w )
            best = maxRef( w->typeDefinition->techLevel, best );
      }
   }
   else if( hasTypeListFC )
   {
      const UInt8 *list = typeList.bytes;
      Int32 i = 0;
      const UInt8 *id   = list + 1;
      for( ; i < list[ 0 ]; i++, id++ )
         if( *id )
            if( findGlobalTypeById( *id ) )
               best = maxRef( best,
                  findGlobalTypeById( *id )->techLevel );
   }
   return best;
}


// The reader of packMountTypeList's list, which Vehicle::read hands it. The list is kept verbatim
// behind its flag and not applied; the bound is the count byte, unsigned, reloaded.
//@WRITTEN 0x004974ec WeaponArray::unpackMountTypeList
void WeaponArray::unpackMountTypeList( StreamIO *s )
{
   UInt8 *list = typeList.bytes;
   hasTypeListFC = 1;
   s->read( list );
   for( Int32 i = 0; i < list[ 0 ]; i++ )
      s->read( list + i + 1 );
}


// Writes the 13-byte summary: the per-mount state bytes, the inline type list copied whole, or a
// count of 0; then the count and that many bytes, one StreamIO::write( UInt8 ) each.
//@WRITTEN 0x00497538 WeaponArray::packMountTypeList
void WeaponArray::packMountTypeList( StreamIO *s )
{
   SSMountTypeList list;
   if( mountRecordsLoaded )
      packMountStateBytesWithCount( list.bytes );
   else if( hasTypeListFC )
      list = typeList;
   else
      list.bytes[ 0 ] = 0;
   s->write( list.bytes[ 0 ] );
   Int32 i = 0;
   const UInt8 *id = &list.bytes[ 1 ];
   for( ; i < list.bytes[ 0 ]; i++, id++ )
      s->write( *id );
}


// One mounted-item state byte per mount, 8 bits each. Reader: unpackWeaponLoadout.
//@WRITTEN 0x004975d4 WeaponArray::packMountStateBytes
void WeaponArray::packMountStateBytes( BitStream *bs ) const
{
   for( Int32 i = 0; i < mounts.size(); i++ )
      bs->writeInt( ( mounts.address() + i )->mountedItemStateByte(), 8 );
}


//@WRITTEN 0x00497610 WeaponArray::unpackWeaponLoadout
void WeaponArray::unpackWeaponLoadout( BitStream *bs )
{
   UInt8 list[ 16 ];
   list[ 0 ] = (UInt8) mounts.size();
   for( Int32 i = 0; i < mounts.size(); i++ )
      list[ 1 + i ] = (UInt8) bs->readInt( 8 );
   applyWeaponLoadout( list );
   if( !initialWeaponSelected )
   {
      selectFirstAvailableWeapon();
      initialWeaponSelected = 1;
   }
}


#if STARSIEGE_VERSION >= 1004
// 1.004: each mount's hard point aim limits (the two angles of each that are not zero) as 1/1024ths, for a
// client of 1.004 or later.  Reader: Vehicle::unpackHardPointAimLimits.
//@1004 0x004998c0
void WeaponArray::packHardPointAimLimits( UInt32, BitStream *bs )
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      bs->writeInt( floatToFixed( mounts[ i ].mount.descriptor->minimumAimAngles[ 0 ] ), 32 );
      bs->writeInt( floatToFixed( mounts[ i ].mount.descriptor->minimumAimAngles[ 2 ] ), 32 );
      bs->writeInt( floatToFixed( mounts[ i ].mount.descriptor->maximumAimAngles[ 0 ] ), 32 );
      bs->writeInt( floatToFixed( mounts[ i ].mount.descriptor->maximumAimAngles[ 2 ] ), 32 );
   }
}
#endif


// Empties every slot through putMountedItem( i, 0 ); a displaced item is marked for delete.
//@WRITTEN 0x0049766c WeaponArray::deleteAllMountedItems
void WeaponArray::deleteAllMountedItems()
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      Weapon *out;
      if( putMountedItem( i, 0, &out ) )
         if( out )
            getManager()->deleteObject( out );
   }
}


// Puts a weapon (or none) into a mount and reports the one it displaced through outOld. Callers
// hand it a weapon (the refit) or null (the part walk, removeObject). Returns whether the mount
// accepted it.
//@WRITTEN 0x004976a4 WeaponArray::putMountedItem
bool WeaponArray::putMountedItem( Int32 index, Weapon *weaponIn, Weapon **outOld )
{

   // The weapon is read through the parameter itself at each use, and both refusals share the one
   // return false at the end.
   if( index >= 0 && index < mounts.size() )             // stable build: a negative index (WeaponArrayMountEvent) is refused too
   {
      // A hard point whose rest-angle kind is 4 makes the weapon instanced.
      if( weaponIn && hardPointInstanced( mounts[ index ] ) )
         weaponIn->markInstanced();

      // The caller's out slot goes straight in and is read back through it at each use, with no
      // null test.
      if( setMountedItem( &mounts[ index ], weaponIn, outOld,
                              ssWaIsServer( this ),
                              getManager()->findObject( ownerVehicleId ) ) )
      {
         if( *outOld )
         {
            SimSet::removeObject( *outOld );
            ( *outOld )->removeMountCallbackEntry( subsystemStateBlock );
            ( *outOld )->setVehicleId( 0 );
            if( damageEC )
               damageEC->removeEntryByCode( index + 0x38 );
         }
         if( weaponIn )
         {
            addObject( weaponIn );
            if( damageEC )
            {
               damageCreateWeaponMountNode( index, weaponIn );
            }
            weaponIn->setVehicleId( ownerVehicleId );
            weaponIn->registerMountCallbackEntry( subsystemStateBlock );
            if( ammoMultiplier != 1 )
               scaleMountAmmoCapacity( ammoMultiplier, weaponIn );
         }

         // The owner is looked up again; a vehicle-typed one recomputes its definition. The
         // lookup is kept for the bytes: with this arm empty the index lives in another place.
         SimObject *veh = getManager()->findObject( ownerVehicleId );
         if( veh )
         {
            BitSet32 type = veh->type;
            if( type & SimVehicleObjectType )
               ( (Vehicle *) veh )->getVehicleDefinition();
         }
         return true;
      }
   }
   return false;
}


//@WRITTEN 0x004977f8 WeaponArray::updateAllMountTransforms
void WeaponArray::updateAllMountTransforms(const EulerF *angles,
                                                    const TMat3F *transform, bool force)
{
   for (Int32 i = 0; i < mounts.size(); ++i)
      mounts[i].mount.updateTransformAndAnimation(angles, transform, force);
}


//@WRITTEN 0x00497838 WeaponArray::refreshAllMountRenderState
void WeaponArray::refreshAllMountRenderState()
{
   for (Int32 i = 0; i < mounts.size(); ++i)
      mounts[i].mount.advanceBoundAnimation();
}


// Sets up the array for its vehicle: marks the mount records loaded, stores the damage, state
// block and owner id, binds each mount to its shape node and, with a type list kept, applies it
// and selects the first available weapon.
//@WRITTEN 0x00497860 WeaponArray::applyLoadoutToAllMounts
void WeaponArray::applyLoadoutToAllMounts( ESShapeInstance *instance, ESDamage *damage,
                                           SimObjectId vehicleId,
                                           Reactor *vehicleStateBlock )
{
   mountRecordsLoaded = 1;
   damageEC = damage;
   subsystemStateBlock = vehicleStateBlock;
   ownerVehicleId = vehicleId;

   for( Int32 i = 0; i < mounts.size(); i++ )
      bindMountToShapeNode( &mounts[ i ], instance );

   if( hasTypeListFC )
   {
      applyWeaponLoadout( typeList.bytes );
      selectFirstAvailableWeapon();
   }
}


// The weapon array a vehicle owns: a SimSet that owns its members, a mount vector (5 per block)
// and four weapon groups, whose element constructor the compiler runs for the member array.
// The flags and counters start cleared, the ammo multiplier and uncharged-fire flag at 1.
//@WRITTEN 0x004978d4 WeaponArray::WeaponArray
WeaponArray::WeaponArray()
   : SimSet( false ),
     mounts( 5 )
{
   mountRecordsLoaded = 0;
   hasTypeListFC     = 0;
   initialWeaponSelected            = 0;
   ownObjects        = true;
   currentGroup      = 0;
   fireRequestMask        = 0;
   allowUnchargedFire            = 1;
   scaledInstanceRecord       = 0;
   ammoMultiplier  = 1;
}


// Sets the type-list flag and copies the 13 bytes from the source's count byte on (the length is
// fixed, never the count).
//@WRITTEN 0x00497954 WeaponArray::setTypeList
void WeaponArray::setTypeList( const SSMountTypeList *src )
{
   hasTypeListFC = 1;
   typeList = *src;
}


// The destructor deletes the scaled-instance record; the mount vector and the SimSet base are
// destroyed after the body.
//@WRITTEN 0x00497970 WeaponArray
WeaponArray::~WeaponArray()
{
   delete scaledInstanceRecord;
   scaledInstanceRecord = 0;
}


// A member that is a mounted item comes off through putMountedItem( i, 0 ) (which does the set
// removal itself); anything else through SimSet::removeObject.
//@WRITTEN 0x004979c0 WeaponArray::removeObject
void WeaponArray::removeObject( SimObject *obj )
{
   for( Int32 i = 0; i < mounts.size(); i++ )
      if( *(SimObject **) ( (UInt8 *) &mounts[ i ] + 0xc8 ) == obj )
      {
         Weapon *out = (Weapon *) obj;
         putMountedItem( i, 0, &out );
         return;
      }
   SimSet::removeObject( obj );
}


// With a state block bound, every member's registered flag is cleared through
// removeMountCallbackEntry( member, 0 ) (a null list: nothing is unregistered), then
// SimSet::onRemove.
//@WRITTEN 0x00497a00 WeaponArray::onRemove
void WeaponArray::onRemove()
{
   if( subsystemStateBlock )
      for( Int32 i = 0; i < objectList.size(); i++ )
      {
         Weapon *w = (Weapon *) objectList[ i ];
         w->removeMountCallbackEntry( 0 );
      }
   SimSet::onRemove();
}


// Handles the WeaponArrayMountEvent (type 0x44a): the event's mount and type id. Id 0 unmounts;
// a known id builds a Weapon, registers it and mounts it; the displaced item, or the refused new
// one, is marked for delete. Every other event goes to SimSet::processEvent.
//@WRITTEN 0x00497a38 WeaponArray::processEvent
bool WeaponArray::processEvent( const SimEvent *ev )
{
   // The event's mount and type id are read at each use; the out slots are the callee's to fill.
   switch( ev->type )
   {
      case WeaponArrayMountEventType:
      {
         const WeaponArrayMountEvent *mountEv = static_cast<const WeaponArrayMountEvent *>( ev );
         if( mountEv->itemTypeId == 0 )
         {
            Weapon *out;
            if( putMountedItem( mountEv->mountIndex, 0, &out ) )
               if( out )
                  getManager()->deleteObject( out );
         }
         else if( findGlobalTypeById( mountEv->itemTypeId ) )
         {
            Weapon *w = new Weapon( mountEv->itemTypeId );
            getManager()->addObject( w );
            Weapon *out;
            if( putMountedItem( mountEv->mountIndex, w, &out ) )
            {
               if( out )
                  getManager()->deleteObject( out );
            }
            else
               getManager()->deleteObject( w );
         }
         break;
      }
      default:
         return SimSet::processEvent( ev );
   }
   return true;
}


// Answers three queries:
//   0x402  SimRenderQueryImageType: every mounted item answers it first, then the query falls
//          through to SimObject::processQuery.
//   0x407  SimCollisionImageQueryType: each slot's collision image is appended to the query's
//          image list; answered true.
//   0x492  mount an item: putMountedItem's answer.
// The query record of 0x492: the mount, the item to mount, the displaced item's out slot.
class SSWeaponArrayMountQuery : public SimQuery
{
public:
   Int32 mount;
   Weapon *item;
   Weapon *displaced;
};

//@WRITTEN 0x00497b04 WeaponArray::processQuery
bool WeaponArray::processQuery( SimQuery *q )
{
   switch( q->type )
   {
      case SS_QUERY_WEAPON_ARRAY:
      {
         SSWeaponArrayMountQuery *mq = (SSWeaponArrayMountQuery *) q;
         return putMountedItem( mq->mount, mq->item, &mq->displaced );
      }
      case SimCollisionImageQueryType:
      {
         SimCollisionImageQuery *cq = (SimCollisionImageQuery *) q;
         for( Int32 i = 0; i < mounts.size(); i++ )
         {
            cq->image[ cq->count ] = mounts[ i ].getCollisionImage();
            cq->count++;
         }
         break;
      }
      case SimRenderQueryImageType:
      {
         for( Int32 i = 0; i < mounts.size(); i++ )
         {
            Weapon *item = mounts[ i ].mount.shippedWeapon;
            if( item )
               item->processQuery( q );
         }
      }                                                        // falls into the default call
      default:
         return SimObject::processQuery( q );
   }
   return true;
}


// The instance is asked for explicitly: -Jg generates only the instances the source names, and
// Vector<HardPoint>::resize is reached only through the inline increment().
template class Vector< HardPoint >;
template class Vector< HardPointDefinition >;   // the test fixtures size one with setSize, which reaches resize the same way

// Builds the mounts from the hard-point rows: grows the mount vector until each row's mount index
// fits, constructs each new mount in place, binds the mount to its row, gives every group the
// mount count and sets group 3's firing mode to 2.
//@WRITTEN 0x00497bc4 WeaponArray::buildWeaponSlotsFromInventory
void WeaponArray::buildWeaponSlotsFromInventory( const Vector<HardPointDefinition> &hardPoints )
{
   for( Int32 i = 0; i < hardPoints.size(); ++i )
   {
      // Grow until this hard point's mount index fits; the row's key and the vector's count are
      // re-read on every pass.
      while( hardPoints.address()[ i ].key + 1 > mounts.size() )
      {
         mounts.increment();

         // The placement new of the new last mount. A failed resize leaves the array null and
         // constructs at a small absolute address, as the original does.
         new( &mounts.last() ) HardPoint;
      }

      // Bind the mount the row names to the row; the index is re-read from the row.
      ( (SSMount *) ( mounts.address() + hardPoints.address()[ i ].key ) )->resolveNodeName( hardPoints.address() + i );
   }

   // Every group learns how many mounts exist; the count is read from the vector each pass.
   for( Int32 g = 0; g < SS_WEAPON_GROUP_RECORDS; ++g )
      getWeaponGroup( g )->setMountCount( mounts.size() );

   // Group 3 alone gets firing mode 2.
   getWeaponGroup( 3 )->skipCooldown = SSWeaponGroup::FireSingle;
}


// The weapon group record by index, unchecked.
//@WRITTEN 0x00497cb8 WeaponArray::getWeaponGroup
SSWeaponGroupSlots *WeaponArray::getWeaponGroup( Int32 group )
{
   return &groups[ group ];
}


// Repairs the current group's selection, then use it directly as a mount index.
//@WRITTEN 0x00497cc8 WeaponArray::getSelectedWeapon
Weapon *WeaponArray::getSelectedWeapon()
{
   Int32 selected = getWeaponGroup( currentGroup )->getSelected();
   if( selected >= 0 )
      return mounts[ selected ].mount.shippedWeapon;
   return 0;
}


//@WRITTEN 0x00497cfc updateWeaponGroupCooldown
static void updateWeaponGroupCooldown( WeaponArray *weaponArray )
{
   WeaponArray *wa = weaponArray;
   SSSNGroup *g = static_cast<SSSNGroup *>( wa->getWeaponGroup( wa->currentGroup ) );
   float now = SS_SN_ARRAY_NOW( wa );

   if( now < g->readyTime )
      return;

   if( g->skipCooldown == SSWeaponGroup::FireRipple )
   {
      float sum = 0.0f;
      Int32 n   = 0;
      for( Int32 i = 0; i < wa->mounts.size(); i++ )
      {
         if( g->getSlot( i ) )
         {
            Weapon *w = wa->mounts[ i ].mount.shippedWeapon;
            if( w )
            {
               sum += w->fireInterval();
               n++;
            }
         }
      }

      if( n )
         g->setReadyTime( sum / ( (float) n * (float) n ) + now );
      else
         g->setReadyTime( now );
   }
   else
      g->readyTime = 0.0f;
}


// Stores the current group's firing mode. Nothing in the image calls it.
//@WRITTEN 0x00497dcc WeaponArray::setCurrentWeaponGroupMode
void WeaponArray::setCurrentWeaponGroupMode( Int32 mode )
{
   SSWeaponGroupSlots *group = getWeaponGroup( currentGroup );
   group->setFiringMode( mode );
}


// The current group's firing mode.
//@WRITTEN 0x00497de4 WeaponArray::getCurrentWeaponGroupMode
Int32 WeaponArray::getCurrentWeaponGroupMode()
{
   SSWeaponGroupSlots *group = getWeaponGroup( currentGroup );
   return group->skipCooldown;
}


// The backward mirror of cycleWeaponInGroup, without the membership tail.
//@WRITTEN 0x00497df4 WeaponArray::selectPreviousUsableWeapon
Int32 WeaponArray::selectPreviousUsableWeapon()
{
   SSWeaponGroupSlots *g = getWeaponGroup( currentGroup );
   Int32 start = g->getSelected();
   g->selectPreviousOccupied();
   while( start != g->getSelected()
          && !getSelectedWeapon() )
      g->selectPreviousOccupied();
   return g->getSelected();
}


// From the repaired selection, steps forward until the selection comes back round or lands on a
// slot holding an item; a final selection that is not a member is cleared to -1. Answers the
// repaired selection.
//@WRITTEN 0x00497e44 WeaponArray::cycleWeaponInGroup
Int32 WeaponArray::cycleWeaponInGroup()
{
   SSWeaponGroupSlots *g = getWeaponGroup( currentGroup );
   Int32 start = g->getSelected();
   g->selectNextOccupied();
   while( start != g->getSelected()
          && !getSelectedWeapon() )
      g->selectNextOccupied();
   if( !g->getSlot( g->getSelected() ) )
      g->setSelected( -1 );
   return g->getSelected();
}


// Finds the lowest-numbered slot holding an item, in the lowest of groups 0..2 that claims it:
// that group becomes current, the slot is selected, the repaired selection answered. Nothing
// found: the current group's repaired selection.
//@WRITTEN 0x00497eb0 WeaponArray::selectFirstAvailableWeapon
Int32 WeaponArray::selectFirstAvailableWeapon()
{
   for( Int32 m = 0; m < mounts.size(); m++ )
      if( itemAt( m ) )
         for( Int32 g = 0; g < 3; g++ )
            if( getWeaponGroup( g )->getSlot( m ) )
            {
               setCurrentGroup( g );
               getWeaponGroup( g )->setSelected( m );
               return getWeaponGroup( g )->getSelected();
            }
   return getWeaponGroup( currentGroup )->getSelected();
}


// Selects the earliest ready weapon and returns its mount. Advances the selection first, then
// scans the member mounts from it round the array: the first enabled one ready before the group's
// readyTime wins at once; otherwise the enabled one with the earliest readiness (from a 1e21
// sentinel). allowCharging false skips charging types; an ammo type with no ammo is skipped; a
// charging type is ready at max( next, chargeTime + chargeStart ).
//@WRITTEN 0x00497f40 selectEarliestReadyWeapon
static Int32 selectEarliestReadyWeapon( WeaponArray *weaponArray, bool allowCharging )
{
   SSWeaponGroupSlots *g = weaponArray->getWeaponGroup( weaponArray->currentGroup );
   g->selectNextOccupied();
   Int32 start = g->getSelected();

   Int32 count    = weaponArray->mounts.size();
   float bestTime = 1e21f;
   Int32 best     = start;

   Int32 step;
   for( step = 0; step < count; step++ )
   {
      Int32 mount = ( start + step ) % count;
      if( !g->getSlot( mount ) )
         continue;

      Weapon *w = weaponArray->itemAt( mount );
      if( !w )
         continue;
      if( ( !allowCharging && w->typeDefinition->hasChargeTime ) || ( w->typeDefinition->usesAmmo && w->ammoCount <= 0 ) )
         continue;

      float ready = w->nextFireTime;
      if( w->typeDefinition->hasChargeTime )
      {
         float charged = w->typeDefinition->chargeTime + w->chargeStartTime;
         if( charged > ready )
            ready = charged;
      }

      if( w->enabled && ready < g->readyTime )
      {
         best = mount;
         break;
      }
      if( w->enabled && ready < bestTime )
      {
         best     = mount;
         bestTime = ready;
      }
   }

   g->setSelected( best );
   return best;
}


// The mission-editor inspector pair. One Inspect list per slot, tag 0x3f805 + slot, whose entries
// are { 0x1fc21, -1 } then the tag pair of every weapon type the slot's hard point admits (rest
// angle kind 4 or a type with a model name, and the hard point's size class at least the type's),
// the mounted type's tag appended when not among them. The list lengths written are kept per slot
// so the read can skip the entries.
static Int32 sWaInspectListLen[ 12 ];

// Reads each slot's selected tag back (the list's own entries skipped), maps it to the id of the
// type whose short or long name tag it is (0 if none), and applies the resulting count and ids as
// a loadout.
//@WRITTEN 0x004980a4 WeaponArray::inspectRead
void WeaponArray::inspectRead( Inspect *insp )
{
   SSMountTypeList list;
   list.bytes[ 0 ] = (UInt8) mounts.size();
   Int32 tag;
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      insp->read( IDSTR_HARDPOINT1 + i, tag, sWaInspectListLen[ i ], (Inspect::SimTagValPair *) 0 );
      VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
      list.bytes[ i + 1 ] = 0;
      for( Int32 t = 0; t < types->size(); t++ )
      {
         if( tag == (*types)[ t ]->shortNameTag || tag == (*types)[ t ]->longNameTag )
         {
            list.bytes[ i + 1 ] = (UInt8) (*types)[ t ]->weaponId;
            break;
         }
      }
   }
   applyWeaponLoadout( list.bytes );
}


// Writes one list per slot through Inspect::write( tag, value, n, pairs ).
//@WRITTEN 0x004981a0 WeaponArray::inspectWrite
void WeaponArray::inspectWrite( Inspect *insp )
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      Weapon *w = itemAt( i );
      Int32 cur;                                               // an if/else, not a ternary initialiser
      if( w )
         cur = w->typeDefinition->longNameTag;
      else
         cur = -1;
      bool  found = false;
      VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
      Inspect::SimTagValPair *pairs =
         new Inspect::SimTagValPair[ types->size() + 5 ];
      Int32 n = 0;
      pairs[ n ].tag = IDSTR_NONE;
      pairs[ n ].val = -1;
      n++;
      for( Int32 t = 0; t < types->size(); t++ )
      {
         SSWeaponTypeDefinition *rec = (*types)[ t ];
         // Two nested tests, not one `( a || b ) && c`: `this` then stays in its slot.
         if( mounts[ i ].mount.descriptor->restAngleKind == 4 || rec->modelName[ 0 ] != 0 )
         {
            if( mounts[ i ].mount.descriptor->sizeClass >= rec->sizeClass )
            {
               Int32 tag = rec->longNameTag;
               if( tag == cur )
                  found = true;
               pairs[ n ].tag = tag;
               pairs[ n ].val = tag;
               n++;
            }
         }
      }
      if( !found && cur != -1 )
      {
         pairs[ n ].tag = cur;
         pairs[ n ].val = cur;
         n++;
      }
      sWaInspectListLen[ i ] = n;
      insp->write( IDSTR_HARDPOINT1 + i, cur, n, pairs );
      delete [] pairs;
   }
}


//@WRITTEN 0x00498364 WeaponArray::restartChargeClocks
void WeaponArray::restartChargeClocks()
{
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      Weapon *w = itemAt( i );
      if( w && w->typeDefinition->hasChargeTime )
         w->chargeStartTime = w->getManager()->getCurrentTime();
   }
}

// True when any mount's weapon is a charging type and charged. The charge byte is read twice:
// once in the && chain, once inside charged().
//@WRITTEN 0x004983b4 WeaponArray::anyMountReady
bool WeaponArray::anyMountReady()
{
   Int32 i;

   // The count is re-read at the top of every iteration, not cached.
   for( i = 0; i < mounts.size(); ++i )
   {
      Weapon *mount = itemAt( i );
      if( mount && mount->typeDefinition->hasChargeTime && mount->charged() )
         return true;
   }

   return false;
}


// The group record's constructor: the four dwords, then all twelve membership bytes set.
//@WRITTEN 0x00498434 SSWeaponGroupSlots::SSWeaponGroupSlots
SSWeaponGroupSlots::SSWeaponGroupSlots()
{
   selected     = 0;
   readyTime    = 0;
   skipCooldown = FireRipple;
   count        = 0;
   for( Int32 s = 0; s < 12; s++ )
      member[ s ] = 1;
}


// Sets a membership byte, a raw byte store; an index outside 0..11 is ignored.
//@WRITTEN 0x00498458 SSWeaponGroupSlots::setSlot
void SSWeaponGroupSlots::setSlot( Int32 index, bool m )
{
   if( index < 12 && index >= 0 )
      member[ index ] = m;
}


// Replaces a membership byte by its logical NOT. Nothing in the image calls it.
//@WRITTEN 0x00498468 SSWeaponGroupSlots::toggleSlot
void SSWeaponGroupSlots::toggleSlot( Int32 index )
{
   if( index < 12 && index >= 0 )
   {
      member[ index ] = !member[ index ];
   }
}


void *weaponTypeRecordAt( Int32 index );
Int32 weaponTypeRecordCount();

// The membership byte, 0 outside 0..11.
//@WRITTEN 0x00498480 SSWeaponGroupSlots::getSlot
bool SSWeaponGroupSlots::getSlot( Int32 index )
{
   if( index < 12 && index >= 0 )
      return member[ index ];
   return 0;
}


// Stores the group's mount count, the bound the selection wraps against.
//@WRITTEN 0x00498490 SSWeaponGroup::setMountCount
void SSWeaponGroup::setMountCount( Int32 mounts )
{
   count = mounts;
}


// Counts the members among indices 0 .. count-1 (the group's own count), not among the twelve
// slots the record has room for.
//@WRITTEN 0x00498494 SSWeaponGroup::countOccupiedSlots
Int32 SSWeaponGroup::countOccupiedSlots() const
{
   Int32 n = 0;                                  // no null test: the original routine starts at the loop
   for( Int32 i = 0; i < count; i++ )
      if( static_cast<SSWeaponGroupSlots *>( const_cast<SSWeaponGroup *>( this ) )->getSlot( i ) )
         n++;
   return n;
}


// Zeroes the twelve membership bytes, nothing else.
//@WRITTEN 0x004984bc SSWeaponGroupSlots::clearTable
void SSWeaponGroupSlots::clearTable()
{
   for( Int32 i = 0; i < SS_WEAPON_GROUP_SLOTS; i++ )
      member[ i ] = 0;
}


// Selects a mount; an index outside 0..count-1 stores -1.
//@WRITTEN 0x004984cc SSWeaponGroupSlots::setSelected
void SSWeaponGroupSlots::setSelected( Int32 index )
{
   if( index >= 0 && index < count )
      selected = index;
   else
      selected = -1;
}


// Repairs the selected mount and advances when it is not in the group.
//@WRITTEN 0x004984e4 SSWeaponGroupSlots::getSelected
Int32 SSWeaponGroupSlots::getSelected()
{
   if( count <= 0 ) {
      return selected = -1;
   }
   if( selected < 0 || selected >= count )
      selected = 0;
   if( !getSlot( selected ) )
      selectNextOccupied();
   return selected;
}


// Steps forward from the selection (a negative one is first set to 0) over count probes,
// wrapping modulo count; the first member found is stored and returned, none stores and returns
// -1. The probe is computed twice (test, then store).
//@WRITTEN 0x00498528 SSWeaponGroupSlots::selectNextOccupied
Int32 SSWeaponGroupSlots::selectNextOccupied()
{
   if( selected < 0 )
      selected = 0;
   for( Int32 step = 1; step <= count; step++ )
      if( member[ ( selected + step ) % count ] )
         return storeSelected( ( selected + step ) % count );
   return selected = -1;
}


// The backward mirror, probing ( count + selected - step ) % count.
//@WRITTEN 0x00498574 SSWeaponGroupSlots::selectPreviousOccupied
Int32 SSWeaponGroupSlots::selectPreviousOccupied()
{
   if( selected < 0 )
      selected = 0;
   for( Int32 step = 1; step <= count; step++ )
      if( member[ ( count + selected - step ) % count ] )
         return storeSelected( ( count + selected - step ) % count );
   return selected = -1;
}


// Writes the pending fire-request mask (12 bits) and the uncharged-fire flag, then clears the
// mask. Called out of line from packVehicleState.
//@WRITTEN 0x004985c8 WeaponArray::packAndClearPendingCommand
void WeaponArray::packAndClearPendingCommand( BitStream *bs )
{
   bs->writeInt( fireRequestMask, 12 );
   bs->writeFlag( allowUnchargedFire );
   fireRequestMask = 0;
}


// The server half of WeaponArray::packAndClearPendingCommand: the twelve-bit read is ORed into the mask
// byte only (fireRequestMask), then the flag is read (allowUnchargedFire).
//@WRITTEN 0x004985fc WeaponArray::readStateBitsAndFlag
void WeaponArray::readStateBitsAndFlag( BitStream *bs )
{
   fireRequestMask |= (UInt8) bs->readInt( 12 );
   allowUnchargedFire = bs->readFlag();
}


// The six weapon-group key actions: select, cycle, group select, group step, mode toggle and
// membership toggle. Takes the raw vehicle weaponArray pointer; every float-to-int is a C
// conversion (round toward zero). The select action tests the mount index against the count only;
// the membership toggle tests the unconverted value against the count as floats. No default arm.
//@WRITTEN 0x00498658 WeaponArray::handleWeaponGroupAction
void WeaponArray::handleWeaponGroupAction( Int32 action, float value )
{
   WeaponArray *wa = this;

   switch( action )
   {
      case IDACTION_WEAPON_SELECT:
      {
         if( wa->itemAt( (Int32) value ) )
         {
            wa->currentGroup = 3;
            wa->getWeaponGroup( wa->currentGroup )->setSelected( (Int32) value );
         }
         break;
      }
      case IDACTION_WEAPON_ADJ:
         if( value > 0.0f )
            wa->cycleWeaponInGroup();
         else
            wa->selectPreviousUsableWeapon();
         break;
      case IDACTION_WEAPON_GROUP_SELECT:
         if( value >= 0.0f && value < 3.0f )
         {
            wa->currentGroup = (Int32) value;
            if( !wa->getSelectedWeapon() )
               wa->cycleWeaponInGroup();
         }
         break;
      case IDACTION_WEAPON_GROUP_ADJ:
      {
         Int32 g = wa->currentGroup;
         if( value > 0.0f )
            g = ( g + 1 ) % 3;
         else
            g = ( g + 2 ) % 3;
         wa->setCurrentGroup( g );
         if( !wa->getSelectedWeapon() )
            wa->cycleWeaponInGroup();
         break;
      }
      case IDACTION_WEAPON_MODE_SELECT:
         if( wa->currentGroup != 3 )
         {
            SSWeaponGroupSlots *grp = wa->getWeaponGroup( wa->currentGroup );
            Int32 mode = ( grp->skipCooldown + 1 ) & 1;
            grp->setFiringMode( mode );
            Console->evaluatef( "$Client::WeaponGroup%dMode = %d;", wa->currentGroup, mode );
         }
         break;
      case IDACTION_WEAPON_GROUP_TOGGLE:
         if( value >= 0.0f && (float) wa->mounts.size() > value && wa->currentGroup < 3 )
         {
            SSWeaponGroupSlots *grp = wa->getWeaponGroup( wa->currentGroup );
            if( grp->getSlot( (Int32) value ) )
               grp->setSlot( (Int32) value, false );
            else if( value >= 0.0f && (float) wa->mounts.size() > value )
            {
               grp->setSlot( (Int32) value, true );
               grp->setSelected( (Int32) value );
            }
            Console->evaluatef( "$Client::Weapon%dInGroup%d = %s;", (Int32) value, wa->currentGroup,
                                grp->getSlot( (Int32) value ) ? "true" : "false" );
         }
         break;
   }
}


//@WRITTEN 0x004988dc WeaponArray::deleteMountedItem
void WeaponArray::deleteMountedItem( Int32 mountIndex )
{
   Weapon *out;                                                        // not initialised, as in the original
   putMountedItem( mountIndex, 0, &out );
   if( out )
      getManager()->deleteObject( out );
}



// The scaled-instance owner. A scale whose square distance from 1 is under 1e-12 destroys the
// record; otherwise a missing record is built and every mounted item is reparented into it, then
// the record is (re)initialised with the manager and the scale.
static inline bool scaleIsUnity( float scale )
{
   return IsEqual( scale, 1.0f );
}

//@WRITTEN 0x00498900 WeaponArray::createScaledInstanceRecord
void WeaponArray::createScaledInstanceRecord( float scale )
{
   if( scaleIsUnity( scale ) )
   {
      delete scaledInstanceRecord;
      scaledInstanceRecord = 0;
      return;
   }
   if( !scaledInstanceRecord )
   {
      scaledInstanceRecord = new SSScaledInstanceRecord;
      for( Int32 i = 0; i < mounts.size(); i++ )
      {
         Weapon *w = itemAt( i );
         if( w )
            w->reparent( scaledInstanceRecord );
      }
   }
   scaledInstanceRecord->init( getManager(), scale );
}


// The range by value: max() takes it from a stack copy.
inline float Weapon::getRange()
{
   return projectileDef->range;
}

// The longest range of any mounted item: the item is tested, its definition is not
// (the definition is null until initWeaponVisualsAndLight binds it).
//@ 0x004989e0
float WeaponArray::maxMountedItemRange()
{
   float best = 0.0f;
   for( Int32 i = 0; i < mounts.size(); i++ )
   {
      Weapon *item = mounts[ i ].mount.shippedWeapon;
      if( item != 0 )
         best = max( best, item->getRange() );
   }
   return best;
}


// `this` is not read. An ammo weapon's capacity becomes perUnit * multiplier
// and its ammo grows by perUnit * ( multiplier - 1 ).
//@WRITTEN 0x00498a3c WeaponArray::scaleMountAmmoCapacity
void WeaponArray::scaleMountAmmoCapacity( Int32 multiplier, Weapon *w )
{
   if( w && w->typeDefinition->usesAmmo )
   {
      w->ammoCapacity  = w->typeDefinition->ammoCapacity * multiplier;
      Int32 ammo = w->ammoCount;
      w->ammoCount = ammo + w->typeDefinition->ammoCapacity * ( multiplier - 1 );
   }
}


// The inverse. Capacity returns to exactly one unit, and the ammo loses the current multiplier's
// difference (ammoMultiplier is still unchanged when the caller invokes it), clamped at zero.
//@WRITTEN 0x00498a80 WeaponArray::scaleMountAmmoReset
void WeaponArray::scaleMountAmmoReset( Weapon *w )
{
   if( w && w->typeDefinition->usesAmmo )
   {
      w->ammoCapacity = w->typeDefinition->ammoCapacity;
      Int32 ammo = w->ammoCount;
      ammo -= w->typeDefinition->ammoCapacity * ( ammoMultiplier - 1 );
      if( ammo <= 0 )
         ammo = 0;
      w->setAmmoCount( ammo );
   }
}


// The ammo-pack multiplier setter: from 1 to another level scales every mount's ammo up, from
// another level back to 1 resets it; anything else changes nothing and returns false. The
// multiplier is re-read at each of the two tests rather than cached.
//@WRITTEN 0x00498acc WeaponArray::setAmmoMultiplier
bool WeaponArray::setAmmoMultiplier( Int32 level )
{
   if( ammoMultiplier == 1 && level != 1 )
   {
      for( Int32 i = 0; i < mounts.size(); i++ )
         scaleMountAmmoCapacity( level, itemAt( i ) );
      ammoMultiplier = level;
      return true;
   }

   if( ammoMultiplier != 1 && level == 1 )
   {
      for( Int32 i = 0; i < mounts.size(); i++ )
         scaleMountAmmoReset( itemAt( i ) );
      ammoMultiplier = level;
      return true;
   }

   return false;
}


// The two Vehicle routines below read the vehicle's WeaponArray through its own members, and are
// written here because WeaponArray is this file's class.


