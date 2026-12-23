//
// projectileGhostFields.h -- the .dat fields that decide the shape of a Projectile ghost record (tag 266).
//
// A separate header from ssProjectileGhost.h for the same reason ssBeamDefs.h is separate from
// ssBeam.h: the producer is ssComponentDefs.cpp, which parses datprojectile.cs and has no
// business including the sim object graph, and the consumer is ssProjectileGhost.cpp.
//
// A Projectile create record is read by unpackMovementUpdate, reached from Projectile::unpackUpdate
// when the object has no manager yet.  Its first act is a six-bit read handed to
// findEntryByIdInGlobalTable.  Three of the record's later blocks are present or absent according
// to bytes of the projectile definition which never appear on the wire, so the definition columns
// that gate them are read from the .dat script here.
//
#ifndef _SSPROJECTILEDEFS_H_
#define _SSPROJECTILEDEFS_H_
#include <types.h>

// Values read by Projectile::onAdd from a original definition. This is a typed semantic projection
// produced by the creator that writes each value; it is not an offset view of the original record.
struct SSProjectileOnAddDef
{
   unsigned char setObjectFlag01000000; // creator's definition flag, consumed by onAdd
   unsigned char setObjectFlag20000000; // creator's definition flag, consumed by onAdd
   unsigned char callStampSlot;         // creator's definition stamp slot, consumed by onAdd
   float removeSetThreshold;            // creator's definition threshold, consumed by onAdd
};

// Retained beam columns written by newBeam.
// Offsets in the names refer to the original definition, not this semantic parent row.
struct SSBeamRuntimeColumns
{
   float damageMax, damageMin; // argv[11] * (1 +/- 0.01L * argv[12]); each input first stored as float
   float startWidth, endWidth; // argv[23], argv[24]
   unsigned char hasTexture;
   char opaqueTexture[32], translucentTexture[32];
   float colourRed, colourGreen, colourBlue; // argv[27..29] * original extended 1/255
   float beamOpacity, beamLength, segmentFc;
   unsigned char beamFlag;
};

#endif
