//
// ssProjectileGhost.h -- the class Starsiege ghosts under persistent tag 266 (0x10a), Projectile.
//
// A ghost record carries no length prefix, so a class that is not understood ends the connection
// (netGhostManager.cpp): the reader has to consume exactly the right bits. A second class named
// `Projectile` would make IMPLEMENT_PERSISTENT_TAG ambiguous, so this one is SSProjectileGhost.
//
//    RTTI descriptor   sizeof 0x488   nameoff 0x30
//    base               SimMovement (descriptor), flags 0x3
//    object, 62 slots, destructor at slot 7
//    packUpdate   slot 25    43 real bytes
//    unpackUpdate   slot 26   212 real bytes
//
// No base-class unpack is on the path: Projectile::unpackUpdate calls unpackMovementUpdate
// plus setProjectileTargetObject and setVec3Field_0x194, and none
// of what those call is a SimMovement, SimContainer or SimNetObject unpack. The bases contribute zero
// bits, so this class is declared on SimNetObject, as DropPod and ESBeam are.
#ifndef _SSPROJECTILEGHOST_H_
#define _SSPROJECTILEGHOST_H_

#include <simNetObject.h>
#include <m_point.h>
#include <projectileGhostFields.h>

class BitStream;

// The ghost class tag, 266 = 0x10a. Defined here and not in FearDcl.h, which hundreds of
// translation units include, for a constant exactly one uses.
#define ProjectilePersTag              (266)


// The members are listed in the unpacker's read order. The offsets are this object's own, off one
// base (`this` is kept in one register throughout), as in PilotData. sourceIndex, direction, velocity and
// targetIndex are wire quantities the object never stores, so they have no offset.
class SSProjectileGhost : public SimNetObject
{
      typedef SimNetObject Parent;

   public:
      // Retained for codec regression fixtures; the full Projectile owns tag266.

      // The object fields this transcription declares, by original offset. The names are
      // projectile.h's for the same offsets; armed, suppressed,
      // ownerFlag and def are also named by SSProjectileState (shouldProjectileCollide).

      Int32   defId;
      Int32   sourceIndex;    // the 10 bits, kept so a test can see them
      Int32   ownerObjectId;       // the resolved source's id
      Int32   ownerClientId;       // the resolved source's client id, under a container-flag test
      UInt8   targetFlag;     // the flag. packUpdate's ONLY field.
      UInt8   dampPending;    // set under the flag
      UInt8   hasSpeed;
      Point3F direction;      // the polar unit vector, matrix row 1
      Point3F velocity;       // direction * readInt(12), through setVec3Field
      UInt8   armed;
      float   chargeThreshold;        // readFloat(12) * 30.0f
      UInt8   ownerFlag;
      UInt8   suppressed;
      float   burnIntervalAt;       // readFloat(12) * 30.0f
      UInt8   turnRateSelector;
      float   rateTimeoutAt;       // readFloat(12) * 30.0f
      Int32   targetIndex;
      Int32   targetSlot;
      float   correctionDuration;       // (readInt(8) + 1) * (1/256), or -1 when no source resolved
      Point3F correctionVelocity;       // a second polar unit vector, scaled by readInt(13) * 0.04

      // The impact record, taken when defId == 0.  unpackImpactRecord.
      UInt8   isImpact;
      Int32   impactEffectId;       // readInt(8) + 0x55c1c, or -1 on the all-ones value
      UInt8   impactWantDebris;
      Int32   ownerReplayValue;       // 0, or a looked-up object's id
      Point3F impactAxis;      // a polar unit vector, 3 and 3 bits
      UInt8   alternateArm;

      SSProjectileGhost();

      // The ghost path: the original unpackUpdate. No packer is written (no packet travels that way).
      void unpackUpdate( Net::GhostManager *gm, BitStream *stream );
};

#endif
