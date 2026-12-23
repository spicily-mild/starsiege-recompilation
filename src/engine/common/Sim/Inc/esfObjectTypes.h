//----------------------------------------------------------------------------


//----------------------------------------------------------------------------

#ifndef _ESFOBJECTTYPES_H_
#define _ESFOBJECTTYPES_H_

#define SimMarkerObjectType	(1 << 10)
#define SimTriggerObjectType  (1 << 11)

// these object types extend the set defined in simObjectTypes.h
#include <simObjectTypes.h>

// Starsiege's own bits of SimObject::type.  Several bits move together: a vehicle's constructor and tick set
// Targetable, Damageable and Armed from its live state, so a destroyed one drops them.
enum
{
   SSStaticShapeObjectType      = 0x00001000,   // StaticShape's constructor sets it
   SSStaticInteriorObjectType   = 0x00002000,   // StaticInterior::ObjectType
   SSDestroyedVehicleObjectType = 0x00004000,   // the whole type word a destroyed vehicle is left with
   SSHercObjectType             = 0x00008000,   // a Herc; the map icon and the projectile source mask test it
   SSTargetableObjectType       = 0x00010000,   // may be ordered to attack and tracked; cleared when destroyed
   SSDamageableObjectType       = 0x00020000,   // set with Targetable while alive (a shape: no damage parent)
   SSArmedObjectType            = 0x00040000,   // the weapon array has at least one weapon
   SSNavMarkerObjectType        = 0x00080000,   // ESNavMarker's constructor sets it
   SSShapeGroupObjectType       = 0x00100000,   // ShapeGroupRep's constructor sets it
   SSTankObjectType             = 0x00200000,   // a Tank
   SSTargetedProjectileObjectType = 0x01000000, // a projectile whose definition sets the target type bit
   SSFlyerObjectType            = 0x02000000,   // a Flyer
   SSGuidedProjectileObjectType = 0x20000000,   // a projectile whose definition is guided (isGuided)

   // The combinations the original code tests as one mask
   SSVehicleLikeObjectTypes     = SimVehicleObjectType | SSDestroyedVehicleObjectType,   // a live or destroyed vehicle
   SSAliveObjectTypes           = SSTargetableObjectType | SSDamageableObjectType,       // set while not destroyed
   SSStaticSceneryObjectTypes   = SSStaticShapeObjectType | SSStaticInteriorObjectType,  // static shape or interior
   // what the camera and search queries collide with
   SSSolidObjectTypes           = SimVehicleObjectType | SSStaticShapeObjectType | SSStaticInteriorObjectType
};

// A Turret's bit is StaticShape::TurretTypeMask.
// NOTE:  If you add or modify these types, you will also have to make
//  a modification to the RegisterObjects.cs script file.  Make sure
//  that all types are registered with the MissionEditor using the 
//  MissionRegType console command.

#endif
