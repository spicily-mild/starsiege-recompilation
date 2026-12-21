#ifndef _SSPROJECTILEDEFINITIONSTORE_H_
#define _SSPROJECTILEDEFINITIONSTORE_H_

#include <types.h>
#include <tVector.h>

// Original get-or-create411bcc allocates164 bytes. Offsets follow the creator stores
// and the projectile/beam readers; unnamed or unclassified bytes stay explicit.
class SSProjectileDefinitionRecord
{
public:
   SSProjectileDefinitionRecord() {}   // empty: the original allocation keeps its null test around it, the fields are memset afterwards
   Int32 id;
   char opaqueShapeName[32];
   char translucentShapeName[32];
   Int32 impactEffect;            // (the beam hit effect used when nothing below applies)
   Int32 shieldImpactEffect;            // (the beam hit effect on a vehicle whose shield absorbs the hit (applyImpact))
   Int32 terrainImpactEffect;            // (the beam hit effect on terrain (applyImpact))
   mutable Int32 impactSoundId;         // (sound cached for impactEffect)
   mutable Int32 shieldImpactSoundId;         // (sound cached for shieldImpactEffect)
   mutable Int32 terrainImpactSoundId;         // (sound cached for terrainImpactEffect)
   float acceleration;
   float muzzleSpeed;         // (rate the beam head and tail advance)
   float maxSpeed;
   float impulse;
   float range;
   float armDistance;
   float lifetime;
   UInt8 animatesShape;
   UInt8 appliesForce;
   UInt8 suppressesForce;
   UInt8 facesCamera;                // (beam ribbon turns to face the camera rather than use the fixed axis)
   UInt8 emitsSmoke;
   float lightRange;
   ColorF lightColour;
   bool  isBeam;
   float damageMax;
   float damageMin;
   float startWidth;
   float endWidth;
   UInt8 hasTexture;
   char opaqueTexture[32];
   char translucentTexture[32];
   float beamColour[3];
   float beamOpacity;
   float beamLength;
   float segmentFc;
   UInt8 beamFlag;
   UInt8 canCollide;
   Int32 tracksTarget;
   UInt8 isGuided;   // the creators set it from the turn-rate argument and the projectile / beam steer on it
   UInt8 homesOnRadar;
   UInt8 homesOnHeat;
   float turnRate;           // (guidance blend target; below 1.0 the beam steers toward its aim point)
   float turnJitter;           // (per-axis random wobble applied to the beam direction each segment)
   UInt8 rollCorrection;
   float rateTimeout;
   Int32 passedTargetKind;
   float damage;
   float proximityRadius;
   UInt8 setsTargetTypeBit;               // (sets type bit 0x01000000 on the projectile; the beam adds it to its LOS mask when clear)
   UInt8 gatedByArming;
   float armDuration;
   float burnInterval;
   UInt8 terrainCrossing;
   UInt8 survivesExpiry;
   UInt8 cruises;
   UInt8 gatedByOwnerRange;
   UInt8 followsTerrain;
   float proximityFuseRadius;
   float blastRadius;
   float impactChannels[8];
};

extern VectorPtr<SSProjectileDefinitionRecord*> gSsProjectileDefinitions; // original vector736530, pointer array73653c
SSProjectileDefinitionRecord *findProjectileDefinitionRecord(Int32 id);
SSProjectileDefinitionRecord *getOrCreateProjectileDefinitionRecord(Int32 id);

#endif
