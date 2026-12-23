#ifndef _SSBEAM_H_
#define _SSBEAM_H_
// Original ESBeam: RTTI48cb50, size548, vtable6da2e4.
// Registration awaits production definition-command wiring and projectile helper linkage.
#include <simContainer.h>
#include <m_random.h>
#include <tVector.h>
#include <esBeamRenderImage.h>
//
// ESBeam -- the beam effect object, ghosted under persistent tag 263 (0x107).
//
//    constructRandomizedEffectContainer  200 bytes  (M2)
//    constructRandomizedEffectContainerDefault   58 bytes  (the no-argument sibling)
//    initEffectContainerFields  347 bytes  (M3)
//
// The object is 0x548 bytes (`push 0x548 ; call operator_new` at the only construction site).
// `random` is a Random (seeded with the default prime 0x8377 = 33655),
// 0x3fc bytes, so it spans that run; M3 zeroes the members before and after it. `unusedList` is a
// Vector<unsigned int> built in M2 with block size 5 before M3 runs, ending, which M3
// does not touch. The five Point3F are typed by M2's caller.
//
// A ghost record carries no length prefix, so the reader has to consume exactly the right bits
// (netGhostManager.cpp).
//
//    RTTI descriptor   sizeof 0x548
//    base               SimContainer (descriptor), flags 0x3
//    object, 44 slots, destructor at slot 7
//    packUpdate   slot 25   648 bytes
//    unpackUpdate   slot 26   704 bytes
//
// unpackUpdate calls no base unpack (SimContainer adds no wire bits).
//
// The ghost class tag, 263 = 0x107. Defined here and not in FearDcl.h, which hundreds of
// translation units include, for a constant exactly one uses.
#define ESBeamPersTag                  (263)

// The record is not self-describing: it opens with a six-bit definition id (
// datprojectile.cs's NewBeam ids run to 50), looks it up with findEntryByIdInGlobalTable
// (a linear scan of a global table), and four of the remaining
// fields are present or absent by fields of the definition that never appear on the wire:
//
//
// The newBeam handler stores them: range = atof(argv[3]), beamLength = argv[4],
// segmentFc = min( range, atof(argv[5]) ) (so gate E fires exactly when argv[5] < argv[3]),
// isGuided = argv[6] is 'T'/'t', turnRate = argv[7], turnJitter = argv[8], muzzleSpeed = argv[9], impulse = argv[10],
// facesCamera = argv[22] is 'T'/'t'. The two letter columns are 'T' or 'F' in the script text, which
// ssComponentDefs.cpp's storePositional() turns into 0.0 through argF().

class SSProjectileDefinitionRecord;
class SimCollisionInfo;
class CollisionSurface;
class SimMessageEvent;
class ESBeam : public SimContainer { typedef SimContainer Parent; public:
   enum Message { MessageExpire = 0, MessageDelete = 1 };   // SimMessageEvent::message: the beam's time is up, then it is deleted
   DECLARE_PERSISTENT( ESBeam );
   Int32   definitionId;            // -1 sentinel.  M2 sets it from the weapon's definition.
   const SSProjectileDefinitionRecord *definition;            // 0
   Int32   shooterId;            // -1 sentinel.  M2 sets it from the weapon's shooter.

   Point3F mountPoint;           // M2 <- the caller's fourth stack argument
   Point3F ribbonAxis;           // M2 <- the caller's second stack argument
   Point3F aimDirection;           // M2 <- the caller's third stack argument
   Point3F firstSegmentEnd;           // zeroed only
   Point3F aimPoint;           // zeroed only

   SimObject *target;          // M2 <- the caller's first stack argument; deleteNotify target
   UInt8   targetIsVehicle;            // 0 (a BYTE)
   UInt8   spacerAfterTargetIsVehicle[ 3 ];
   float   completedLength;            // 0
   float   headLength;            // 0
   float   tailLength;            // 0
   float   endLength;            // 0
   Int32   headIndex;            // 0
   Int32   tailIndex;            // 0
   Int32   segmentCount;            // 0
   Int32   jitterSeed;           // 0

   Random  random;         // seeded with prime; occupies exactly 0x3fc bytes

   float   widthSlope;           // 0
   float   baseWidth;           // 0
   UInt8   finished;           // 0 (a BYTE)
   UInt8   spacerAfterFinished;
   UInt8   endMessagePosted;           // 0 (a BYTE) -- written last but one, out of order
   UInt8   spacerAfterEndMessage;
   float   damageScale;           // 1.0f -- overwritten at the call site, see the .cpp
   float   lastUpdateTime;           // 0
   ESBeamRenderImage *segments;           // 0
   Int32   fillColor;           // 0
   UInt8   textured;           // 0 (a BYTE)
   UInt8   spacerAfterTextured[ 3 ];
   Int32   materialFlags;           // 0
   float   unreadScale;           // 1.0f; never read
   UInt8   translucentSurface;           // 0 (a BYTE)
   UInt8   spacerAfterTranslucent[ 3 ];
   Int32   imageType;           // not written by M3; left uninitialised by the original
   SimObject *shooter;           // 0

   Vector<unsigned int> unusedList;  // constructed in M2 with block size 5

   UInt8   pendingAdd;           // M3 zeroes it; M2 then sets it to 1
   UInt8   expired;           // 0
   UInt8   imagesBuilt;           // 0
   UInt8   spacerEnd;        // the last byte of the 0x548-byte allocation

   ESBeam();
   ESBeam(Int32,Int32,const Point3F&,const Point3F&,const Point3F&,SimObject*);
   ~ESBeam();
   void initializeFields();
   bool onAdd();
   void onRemove();
   void onDeleteNotify(SimObject*);
   bool processEvent(const SimEvent*);
   bool processQuery(SimQuery*);
   float getUpdatePriority(SimNetObject::CameraInfo*,DWORD,int);
   void initializeOnAdd();
   bool handleMessage(const SimMessageEvent*);
   bool advanceTransform();
   void resolveDefinition();
   void allocateSegments();
   void stepSegment(const Point3F*,const Point3F*,float);
   void transform(float);
   void advanceTail();
   void updateHeadPoint();
   void updateTailPoint();
   void applyImpact(SimCollisionInfo*);
   void spawnImpact(const CollisionSurface*,Int32,SimObjectId,bool);
   bool buildLitRenderImage(SimRenderQueryImage*);
   void updateAttachedImage();
   DWORD packUpdate(Net::GhostManager*,DWORD,BitStream*);
   void unpackUpdate(Net::GhostManager*,BitStream*);
};

#endif
