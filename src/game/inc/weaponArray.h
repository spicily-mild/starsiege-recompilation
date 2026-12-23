#ifndef _SSSHIPPEDWEAPONARRAY_H_
#define _SSSHIPPEDWEAPONARRAY_H_

//
// weaponArray.h -- THE original WeaponArray class (sizeof 0x10c), the
// object the Vehicle's weapon array member points at. Moved here verbatim out of ssWeaponArray.cpp, which
// defines every member and still carries the reading above the class; nothing in the declaration
// changed. It is a header now because the chassis initialisers (Tank, Flyer
// and Herc) each inline `new WeaponArray` (`push 0x10c ; call operator new ;
// the constructor call`), which needs the class, not a factory.
#include <new.h>
#include <simBase.h>
#include <tVector.h>
#include <m_point.h>
#include <soundFX.h>
#include <ts_light.h>
#include <fxRenderImage.h>
#include <ssWeaponArray.h>
#include <weaponCollisionImage.h>
#include <ssVehicleDefClasses.h>
#include <datPlugin.h>

class StreamIO;
class BitStream;

class Weapon;
class ESDamage;
class ESShapeInstance;
class SSMount;                           // inc/ssMountNode.h
class Reactor;
class Vehicle;
class SimMovement;
class ESPluginInstance;
class SimEvent;
class TMat3F;
class SSScaledInstanceRecord;
class Inspect;

// The placed Weapon object (size 0x260).  Its declaration was local to
// ssWeaponArray.cpp; GuiVehCustController reads the same object's type id and definition.
class Weapon : public SimObject
{
   typedef SimObject Parent;
public:
   Int32 typeId;                  // constructor's type id; state-byte reads use its low byte
   UInt8 visualsReady;            // set by initWeaponVisualsAndLight; cleared by release
   UInt8 callbackRegistered;             // callback registration flag
   SSWeaponTypeDefinition *typeDefinition;  // findGlobalTypeById(typeId)
   UInt8 enabled;                 // cleared on mount and unmount
   SSMount *mountRecord;                 // mounted slot record
   Int32 ownerVehicleId;               // vehicle id set by the WeaponArray
   UInt8 instanced;               // derived from the type or set when mounted
   UInt8 ignoresMountAim;           // derived from the type
   SFX_HANDLE fireSfxHandle;               // the muzzle sound still playing
   Resource<TSShape> shapeResource;          // the weapon model's locked shape resource
   ESPluginInstance *shapeInstance; // owned shape instance
   TSShapeInstance::Thread *animationThread;   // the fire animation: sequence 0, one cycle per refire delay
   UInt8 threadTriggered;                    // the fire animation is running; cleared when it reaches the end of the refire delay
   float lastFireTime;
   float nextFireTime;
   float chargeStartTime;
   Resource<TSShape> lightResource;          // light resource (never loaded by the original initializer; unlocked by release and ~Weapon; payload type unrecovered)
   UInt8 timedEffectActive;                    // the timed muzzle effect is showing
   UInt8 inSet8D;                   // removeFromSet gate
   float effectDuration;               // the attached effect's animation length, read from its thread on the first frame
   float animationWindowEnd;
   UInt8 timedEffectEnded;                    // the effect has played once (the muzzle flag then shows)
   UInt8 effectShapeChosen;                    // the effect's shape and thread have been selected (onSimRenderQueryImage)
   float effectTime;                  // the time of the last effect frame
   TS::Light light;
   float projectileSpeed;                      // the projectile's muzzle speed (the mean of muzzle and top speed for a charged weapon); aimedVelocity scales by it
   UInt8 applyDrop;                 // set from definition appliesForce && !suppressesForce (ssWeaponArray.cpp); gates the ballistic drop tail of solveInterceptPoint
   class SSProjectileDefinitionRecord *projectileDef;   // projectile definition
   const char *shortName;              // resolved type tag
   UInt8 firedFlag;                      // set when the weapon fires; nothing reads it
   Int32 ammoCount;                   // copied from the type's ammo rule
   Int32 ammoCapacity;                    // ammo capacity
   float energyLevel;                 // energy drain entry level
   float shotPower;              // the energy fraction of the shot, reused by the burst's delayed shots
   Vehicle *burstShooter;          // the shooter of the burst's delayed shots
   Point3F burstLeadPoint;                // copied aim point for delayed burst shots
   const Point3F *burstLeadPointRef;         // targetPoint or null
   SimObject *burstTarget;                  // the target of the burst's delayed shots
   Int32 burstTargetMode;                       // role unrecovered
   SSScaledInstanceRecord *scaledInstanceOwner; // scaled-instance owner back pointer
   fxRenderImage renderImage;           // the weapon's translucent-shape render image, constructed inline by the ctor

   Weapon( Int32 typeId );
   void advanceOneShotAnimation();
   // Two inline member predicates, so the receiver stays in its register (a free inline taking a pointer copies it first), as the target scorer
   // (computeTargetRangeAndBearing) expands them.
   //   ready()   enabled AND now >= next fire time (NaN -> not ready), materialised as a UInt8 (zero, then set to 1).
   //   charged() the type's charge byte again, then now - charge start >= the type's charge time.
   UInt8 ready() { return enabled && getManager()->getCurrentTime() >= nextFireTime; }
   bool charged() { return typeDefinition->hasChargeTime != 0 ? getManager()->getCurrentTime() - chargeStartTime >= typeDefinition->chargeTime : false; }
   ~Weapon();
   bool onAdd();
   void onRemove();
   void spawnProjectile( const TMat3F *muzzle, Vehicle *shooter,
                         const Point3F *leadPoint, SimObject *target,
                         float damageScale, Int32 targetMode );
   bool fireProjectileFromMount( Vehicle *shooter, const Point3F *lead,
                                 SimObject *target, Int32 targetMode );
   bool definitionSelectsAlternateLauncher() const;
   bool definitionDoesNotLandOnTerrain() const;
   void fireBurst();
   void fireBurstShot( Int32 index );
   bool solveInterceptPoint( SimMovement *shooter, SimObject *target, Point3F *out, float bias, Int32 mode );
   bool startMountedEffect();
   void setAmmoCount( Int32 count ) { ammoCount = count; }   // by value: the count is copied before the store
   bool onSimMessageEvent( const SimMessageEvent *event );
   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   void loadShapeAndThreadByName( const char *name, TSShapeInstance **shape, TSShapeInstance::Thread **thread );
   bool onSimRenderQueryImage( SimRenderQueryImage *query );
   void computeMuzzlePointAndDirection( const TMat3F *muzzle, const Point3F *lead,
                                        SimObject *target, float scale );
   virtual void initWeaponVisualsAndLight();
   virtual void releaseWeaponVisualsAndLight();
   float fireInterval();
   float energyFraction();   // energy over the type's limit, 0 for a limit near zero
   void setVehicleId( Int32 id );
   void reparent( SSScaledInstanceRecord *newOwner );
   void removeMountCallbackEntry( Reactor *list );
   void registerMountCallbackEntry( Reactor *list );
   bool startMountedEffectIfEnabled();
   void setMountOccupantAndNotify( SSMount *mount );
   void markInstanced();
   bool isWeaponReadyToFire();
   bool evaluateTargetRangeAndArc( SimMovement *shooter, SimObject *target, Point3F *out );
   void ignoreMountAim();
   TMat3F *getMountWorldTransform();
   float getRange();   // projectileDef->range by value, inline where used (maxMountedItemRange)
};


class SSWeaponGroupSlots : public SSWeaponGroup
{
public:
   SSWeaponGroupSlots();                      // vector_new_ldtc_'s element ctor
   bool getSlot( Int32 index );
   void  setSlot( Int32 index, bool member );
   void  toggleSlot( Int32 index );
   void  clearTable();                          // clearWeaponGroupTable: the twelve membership bytes to 0
   void  setSelected( Int32 index );
   Int32 getSelected();
   Int32 selectNextOccupied();
   Int32 selectPreviousOccupied();
   // The inline store-and-answer the two occupied-slot searches expand: the value is a by-value parameter, so it
   // sits in a register of its own between the store and the return.
   // Firing mode store, expanded inline by setCurrentWeaponGroupMode.
   void setFiringMode( Int32 mode )
   {
      skipCooldown = mode;
   }
   Int32 storeSelected( Int32 index )
   {
      selected = index;
      return index;
   }
};

// SSMountTypeList (the 13-byte counted type list) is declared in ssWeaponArray.h.


class WeaponArray : public SimSet
{
public:
   Vector<HardPoint> mounts;      // count, size, block and flags
                                     //        the 0x138-byte slots
   SSWeaponGroupSlots groups[ 4 ]; // four 0x1c group records (SS_WEAPON_GROUPS_OFF)
   Int32         currentGroup;       // SS_CURRENT_GROUP_OFF
   // THE PER-MOUNT FIRE-REQUEST MASK (ssRecordArms sub 3), twelve bits: updateWeaponFiring consumes it one
   // bit per mount, packAndClearPendingCommand
   // sends and clears it.
   UInt8 fireRequestMask;
   // The charge-bypass flag, 1 at construction.  When set, a charging weapon may be fired before it is charged: fireMountIfReady / requestMountFire skip the charge gate while it is
   // up and fireMountIfReady then fires without a target; fireCurrentWeaponGroup forces it 1 for the salvo and single modes and 0 for
   // the ripple mode, updateWeaponFiring forces it 1 around the unpowered fire arm; it rides the wire next to the mask.
   bool          allowUnchargedFire;
   UInt8         mountRecordsLoaded;  // set by applyLoadoutToAllMounts; the part-type walkers and packMountTypeList read the mount records only while it is set
   UInt8         initialWeaponSelected;             // set after the first unpackWeaponLoadout selects the first weapon
   SimObjectId   ownerVehicleId;        // stored from the fourth applyLoadoutToAllMounts arg (pushed first); findObject key
   ESDamage *damageEC;        // damage-table calls in the weapon loadout path
   Reactor *subsystemStateBlock;  // stored from the fifth arg (pushed last); weapon mount callback context
   class SSScaledInstanceRecord *scaledInstanceRecord;        // destroyOwnedList's list
   Int32         ammoMultiplier;   // 1 = no ammo packs
   UInt8         hasTypeListFC;
   SSMountTypeList typeList;       // count byte, then ids

   WeaponArray();
   void refreshAllMountRenderState();
   void readStateBitsAndFlag( BitStream *bs );   // the server half of packAndClearPendingCommand
   void unpackPartDamageValues( BitStream *bs );  // the reader of WeaponArray::packPartDamageValues
   void updateAllMountTransforms(const EulerF *angles, const TMat3F *transform, bool force);
   ~WeaponArray();
   // The inline mount accessor the original callers expand: the
   // item pointer of mount `index`, null past the end.  Non-virtual and inline, no storage.
   Weapon *getMountItem( Int32 index )
   {
      if( index < mounts.size() )
         return mounts[ index ].mount.shippedWeapon;
      return 0;
   }
   void onRemove();
   void removeObject( SimObject *obj );
   bool processEvent( const SimEvent *ev );
   bool processQuery( SimQuery *q );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );

   // The mounted item of slot i, or 0 past the count: the inline every walker below expands
   // (a check of the count against i, then the item pointer at 0xc8 of the slot).
   Weapon *mountedItem( Int32 i )
   {
      return ( mounts.size() > i ) ? *(Weapon **) ( (UInt8 *) &mounts[ i ] + 0xc8 ) : 0;
   }

   // The same lookup as the WeaponArray's own methods expand it (the count compared against i), as opposed to
   // mountedItem's callers outside the class (i compared against the count).
   Weapon *itemAt( Int32 i )
   {
      return ( i < mounts.size() ) ? *(Weapon **) ( (UInt8 *) &mounts[ i ] + 0xc8 ) : 0;
   }

   // The inline store selectFirstAvailableWeapon expands (the group copied through a register).
   void setCurrentGroup( Int32 group )
   {
      currentGroup = group;
   }

   // The slot record i, or 0 past the count: the inline getRegionPoint expands
   // (a load of the mount count, a compare with the index, then the mount array plus i*0x138).
   HardPoint *mountAt( Int32 i )
   {
      if( mounts.size() <= i )
         return 0;
      return &mounts[ i ];
   }

   // PK0316, each at the original register arity (this in a register).
   float sumPartMass();
   float sumPartCombatValue();
   Int32 maxPartTypeTechLevel();
   void  packMountStateBytesWithCount( UInt8 *buf );
   void  unpackMountTypeList( StreamIO *s );
   void  packMountTypeList( StreamIO *s );
   void  unpackWeaponLoadout( BitStream *bs );
#if STARSIEGE_VERSION >= 1004
   void  packHardPointAimLimits( UInt32 version, BitStream *bs );   // 1.004; read by Vehicle::unpackHardPointAimLimits
#endif
   void  deleteAllMountedItems();
   void  setTypeList( const SSMountTypeList *src );
   void  buildWeaponSlotsFromInventory( const Vector<HardPointDefinition> &hardPoints );
   SSWeaponGroupSlots *getWeaponGroup( Int32 group );
   Weapon *getSelectedWeapon();
   void  setCurrentWeaponGroupMode( Int32 mode );
   Int32 getCurrentWeaponGroupMode();
   Int32 selectPreviousUsableWeapon();
   Int32 cycleWeaponInGroup();
   Int32 selectFirstAvailableWeapon();
   void applyWeaponLoadout( const UInt8 *list );
   void  createScaledInstanceRecord( float scale );
   float maxMountedItemRange();
   void  scaleMountAmmoCapacity( Int32 multiplier, Weapon *w );
   void  scaleMountAmmoReset( Weapon *w );            // this and w in registers; undoes the current ammoMultiplier
   bool  anyMountReady();
   bool  setAmmoMultiplier( Int32 level );
   void  fireCurrentWeaponGroup( bool haveTarget );
   void  packMountStateBytes( BitStream *bs ) const;
   void  packPartDamageValues( BitStream *bs ) const;
   bool  startMountedWeaponEffect( Int32 mount );
   Int32 weaponCount();
   bool putMountedItem( Int32 index, Weapon *weaponIn, Weapon **outOld );
   bool fireMountIfReady( Int32 mount, void *vehicle,
                           const Point3F *aim, void *target, Int32 mode );
   void restartChargeClocks();
   void applyLoadoutToAllMounts( ESShapeInstance *instance, ESDamage *damage,
                                           SimObjectId vehicleId,
                                           Reactor *vehicleStateBlock );
   void deleteMountedItem( Int32 mountIndex );
   bool requestMountFire( Int32 mount, UInt8 force );
   void handleWeaponGroupAction( Int32 action, float value );
   void packAndClearPendingCommand( BitStream *bs );
   void __fastcall damageCreateWeaponMountNode( Int32 mount,
                                               Weapon *weapon );
   bool isMountReloadComplete( Int32 mount );
   bool isCurrentWeaponGroupReady();
};


#endif
