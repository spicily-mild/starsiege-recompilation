#ifndef _SSWEAPONSLOTBUILD_H_
#define _SSWEAPONSLOTBUILD_H_

//
// weaponCollisionImage.h -- the 312-byte weapon slot record (HardPoint), the driver that builds the
// array of them, and the two functions the driver calls.
//
//    BuildWeaponSlotsFromInventory  243 bytes
//    ConstructWeaponSlot            276 bytes  (HardPoint::HardPoint)
//    SetField_0x18                    4 bytes  (ssWeaponGroupSetMountCount)
//
// The record is an SSMount (0xd0) plus a WeaponCollisionImage (0x68, a SimCollisionTS3Image
// subclass with no members): 0x138 = 312, the `push 0x138`.
//

#include <simBase.h>
#include <simCollision.h>
// simCollisionImages.h declares `TSShapeInstance *shapeInst` without declaring the type, so it does
// not compile on its own; simTerrain.h and simInterior.h both pull the shape headers in first.
#include <ts_shapeInst.h>
#include <simCollisionImages.h>
#include <ssMountNode.h>
// ssWeaponArray.h has no includes of its own and must follow simBase.h.
#include <ssWeaponArray.h>
#include <tVector.h>

// WeaponCollisionImage -- original vtable. Only slot 0 (~WeaponCollisionImage)
// and slot 1 (collideWhenShapePresent) are overridden; the class adds no
// members.
class WeaponCollisionImage : public SimCollisionTS3Image
{
public:
   WeaponCollisionImage() {}                  // empty: expands inline at the construction site (no original body)
   // no declared destructor: the original one is the compiler-generated one (no vptr store)

   // A slot whose shape instance is not bound yet (shapeInst) does not collide;
   // otherwise the base's collide answer is returned unchanged.
   bool collide( SimCollisionImage *other, CollisionSurfaceList *list )
   {
      if( shapeInst != 0 )
         return SimCollisionTS3Image::collide( other, list );

      return false;
   }
};


// The record buildWeaponSlotsFromInventory appends, one per definition hard point.
// SS_VEHDEF_HARDPOINT_STRIDE is 92 and the record stride is 312; ssWeaponArray.h has the join.
class HardPoint
{
public:
   SSMount              mount;      // inc/ssMountNode.h
   WeaponCollisionImage image;

   HardPoint();
   UInt8 mountedItemStateByte() const;

   // The image at the mount's world transform: what WeaponArray::processQuery hands a
   // collision query. The call sits in the value stored, so the value is formed before the
   // query's count is read (an add before a load).
   SimCollisionImage *getCollisionImage()
   {
      image.transform = *mount.getWorldTransform();
      return &image;
   }
};

// HardPoint::HardPoint() takes the raw 312 bytes returned by the placement
// operator new, and it returns the slot. The image's constructor runs first, then the
// mount fields.


// ssWeaponGroupSetMountCount: stores its second argument into SSWeaponGroup::count, the
// bound the selection wraps against. The weapon array holds four 28-byte groups
// (getWeaponGroup is this + 0x70 + 28 * i); the build ends by giving each the mount
// vector's count, then sets group 3's skipCooldown to 2, so group 3 starts
// firing flat. Every reader only tests that field against zero; why the value is 2 is not known.
// (now SSWeaponGroup::setMountCount, declared in ssWeaponArray.h)


// buildWeaponSlotsFromInventory. __fastcall, no return value: the first register is the vehicle's
// WeaponArray, the second the definition's hard point tVector.
// Neither may be null. In original order:
//
//     for( i = 0; i < hardPoints->count; ++i )
//     {
//         while( hardPoints[i].mountIndex + 1 > mounts.size() )
//             mounts.increment(); construct the new last element;
//         ssResolveMountNodeName( &mounts[ hardPoints[i].mountIndex ], &hardPoints[i] );
//     }
//     for( g = 0; g < 4; ++g )
//         ssWeaponGroupAt( wa, g )->setMountCount( mounts.size() );
//     ssWeaponGroupAt( wa, 3 )->skipCooldown = 2;
//
// The hard point's first dword is a mount index (the list may be sparse and out of order; mounts it
// never names keep what HardPoint::HardPoint made). The second argument of ssResolveMountNodeName is
// the 92-byte hard point row itself (its address in the array plus 92*i); the mount stores that pointer.

// The definition's hard point tVector, in original layout, as `const void *` like
// ssVehicleDefinition.h's ssDefinition* readers:
//
//    count, capacity, block/flags, array of 92-byte rows
//
// mountIndex is the row's first dword.

// The caller is WeaponArray::buildWeaponSlotsFromInventory( const Vector<HardPointDefinition> & ).

#endif
