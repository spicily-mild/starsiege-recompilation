//
// staticBase.h -- StaticShape, the class Starsiege's mission files store under persistent
// tag 0x00000100.  Recovered from Starsiege.exe.
//
// The class has a constructor (base SimTSShape), a 0x768-byte (1896 bytes) layout, a vtable, read and write.
//
// The name is the original RTTI name: StaticShape : SimTSShape : SimMovingShape : SimShape (not
// Tribes' StaticShape : StaticBase : ShapeBase, which shares no ancestor below SimObject).
// Fields with an established role have semantic names; the rest keep offset names.
#ifndef _SSSHAPEOBJECT_H_
#define _SSSHAPEOBJECT_H_

#include <simTSShape.h>
#include <shadowRenderImage.h>
#include <simShape.h>
#include <simCollisionImages.h>
#include <m_point.h>
#include <ts_shapeInst.h>
#include <tVector.h>
#include <ssTouchPair.h>

#include <staticShapeScriptHooks.h>
#include <ssShapeEvents.h>

// A struct, as inc/simDamageEv.h declares it (the tag has to match the definition).
struct SimDamageEvent;
class SimEditEvent;
class SimTriggerEvent;
class StaticShape;
class ShapeGroupRep;
class ESShapeInstance;
class TargeteurChangedEvent;
class ScanEvent;
class ResourceManager;
class SimFire;
namespace TS { class PartInstance; }

struct SimRenderQueryImage;
class SimCollisionImageQuery;
struct SSVehicleStateQuery;
class SSTargetQueryReply;
struct SSMountNodeQuery;

class StaticShape : public SimTSShape
{
   typedef SimTSShape Parent;

  public:

   enum { NumSlots = 3 };
   enum { NumParts = 8 };
   enum { TurretTypeMask = 0x00800000UL };
   // The ghost update groups packUpdate / unpackUpdate carry.
   enum
   {
      NetMaskPartFlags      = 0x00000010,   // the eight part direction flags (m_parts[].m_flag)
      NetMaskStateFlags     = 0x00000040,   // m_shapeCollFaces..607, m_drawShadow and the shadow update interval
      NetMaskVisibility     = 0x00000080,   // packUpdate's group for damage and the visibility flags: setShapeVisibility posts it
      NetMaskDisplayNames   = 0x00000100,   // the display name and the preferred display name
      NetMaskDebris         = 0x00000200,   // the debris settings (m_debrisEnabled and the fields it gates)
      NetMaskHulkFlags      = 0x00000400,   // m_fireNoAnim and m_hulkFrom
      NetMaskPartThread0    = 0x00000800,   // one bit per part (eight of them, shifted left by the part index): its thread position
      NetMaskPartThreads    = 0x0007f800,   // all eight
      NetMaskTeam           = 0x00080000,   // teamMask
      NetMaskInitial        = 0x80000000UL  // the first update: also carries every part thread position
   };
   enum { SSDamageEffectsActiveFlag = 0x10 }; // latched by markShapeDamagedOnce; drives three fire effects

   // Embedded in StaticShape: a ShadowRenderImage primary base, a SimShapeImageDet secondary
   // base, a back-pointer and a factor. Size 0x230, destructor, constructor;
   // RTTI name StaticShape::SSRenderImage (descriptor).
   class SSRenderImage : public ShadowRenderImage, public SimShapeImageDet
   {
   public:
      StaticShape *owner;                // set to the owner object
      float shadowLightingScale;            // terrain-light luminance multiplier

      SSRenderImage();
      SimShapeImageDet::ShapeImageType getImageType() const { return TS3Image; }
      void render( TS::RenderContext &rc );
      virtual void setShadowDetails( TSRenderContext &rc );

      // The tail of selectShapeAndSnapshotTransform: the next shadow update is due at once and the cached
      // projection is rebuilt.
      void restartShadowUpdates() { nextShadowUpdateTime = -1.0f; shadowSettings.recacheProjection = true; }
   };

   Int32 getDisplayNameTag() const;
   void setDisplayName( const char *text );
   void setPreferredDisplayName( const char *text );
   const char * __fastcall getDisplayName( Int32 viewerTeamMask ) const;
   virtual void buildContainerBox( const TMat3F &transform, Box3F *box );
   void updateShadowLighting();


   // Layout: SimTSShape is 0x334 bytes and this class 0x768.

   // The structure-script block (inc/ssScriptHooks.h): the refresh-pending flag,
   // last attacker, this object's decimal id, class name, six hooks.
   SSStructureScriptHooks m_structureScripts;

   // One byte, not a bool: `read` takes it with read(1,..), unpackUpdate fills it with
   // readInt(4), so it carries four bits of value.
   UInt8   teamMask;
   Int32   getTeam() const { return teamMask; }   // Vehicle::reactToNearbyHostile: the byte comes back widened
   ShapeGroupRep *getDamageGroup();
   bool    m_v5FlagB;                 // version > 4 only in `read`
   bool    m_v5FlagA;                  // version > 4 only in `read`
   bool    m_forcePreferredDisplayName; // target refresh sets it before preferred-name lookup

   // StaticShape::SSRenderImage, size 0x230. Its owner pointer is set by
   // selectShapeAndSnapshotTransform; shadowLightingScale is written by getMaterial. The
   // member is the separately typed SimCollisionTS3Image.
   SSRenderImage shadowRenderImage;
   SimCollisionTS3Image collisionImage; // level, shape, bounds and detail

   ESShapeInstance *shapeInstance;     // primary resource instance
   TS::PartInstance *generatedPartInstance; // fallback built from primary shape

   bool    m_shapeCollFaces;           // inspector IDITG_SHAPECOLLFACES
   bool    m_hulkCollFaces;            // inspector IDITG_HULKCOLLFACES
   bool    m_isShapeTransparent;       // inspector IDITG_ISSHAPETRANSPARENT
   bool    m_disableCollision;         // inspector IDITG_DISABLECOLLISIONS (Tribes StaticBase::disableCollision)

   // Latched from a SimEditEvent's raw `state` byte by processEvent's 0x419 arm
   // (onSimEditEvent), hence UInt8. Its meaning is not known.
   UInt8   m_stateByte608;

   // Eight 12-byte elements, built by `vector_new` with the element constructor (0, -1.0f, 1).
   // unpackUpdate strides 12 across them, reading the thread pointer and the flag.
   struct Part
   {
      TS::ShapeInstance::Thread *m_thread; // + i*12
      float m_animationTime;              // + i*12, -1.0f from the element ctor
      bool  m_flag;                    // + i*12
      // the element ctor `vector_new` runs for each of the eight parts.
      Part()
      {
         m_thread = 0;
         m_animationTime = -1.0f;
         m_flag   = true;
      }
   };
   Part    m_parts[ NumParts ];

   float   m_shadowMinUpdateInterval;    // a raw 4-byte read (record version >= 7); floor of the shadow's update delta, 1000.0f from the constructor
   bool    m_drawShadow;                  // version >= 7 in `read`
   bool    m_debrisEnabled;            // gates custom debris and its serialized fields
   float   m_damageThreshold;
   // The burn timer is half of the burn pair with the burn flag: handleDamageEvent reschedules while
   // m_burning is set and the object is below maximum, and postShapeDamageEvent builds each
   // tick's event with m_burnDamage as its damage.
   float   m_burnDamage;
   bool    m_fireNoAnim;
   bool    m_hulkFrom;
   bool    m_burning;               // "still on fire"
   // The constructor clears it; shapeFlagsChanged tests and clears it. Nothing sets it.
   bool    m_explosionSpawned;
   float   m_blastDamage;                 // version >= 6 only in `read`

   // Explosion resource tags and their detonation delays, consumed by spawnExplosion at 0x452da8.
   // The first tag mirrors SimShape::m_explosionTag on read/write.
   Int32   m_explosionEffectTags[ NumSlots ];
   // Three Point3F members, not an array: the original constructs them one by one (the inline element
   // constructor leaves
   // one address computation each); an array of Point3F makes bcc32 call vector_new.
   Point3F m_pointA0;
   Point3F m_pointA1;
   Point3F m_pointA2;
   float   m_floatsA[ NumSlots ];
   Int32   m_fireEffectTags[ NumSlots ]; // SimFireTable record ids
   Point3F m_fireOffset0;                // SimFire::setObject offsets, one per fire slot
   Point3F m_fireOffset1;
   Point3F m_fireOffset2;
   Int32   m_fireDurations[ NumSlots ];  // SimFire fire-out durations
   Int32   m_fireMessageDelays[ 2 ];     // delayed messages 0x82/0x83

   // The three fire members are SimFire objects made by lookup.  The original
   // shapeFlagsChanged and removal paths access their SimFire::useLight state and notify links.
   SimFire *m_fireEffects[ NumSlots ];

   float   m_debrisOutwardImpulse;     // SimPartDebrisCloud outJ
   Point3F m_debrisSpawnOffset;        // transformed to the cloud origin
   float   m_debrisDuration;           // SimDebris::setDuration
   float   m_debrisSettingsThreshold;  // compared with the cloud's per-piece random draw
   float   m_debrisExplodeProbability; // SimDebris::setExplodeProbability
   float   m_debrisElasticity;         // SimDebris::setElasticity
   float   m_debrisSinkDepth;          // SimDebris::setSinkDepth

   // The default display name is either text or a dictionary tag. The preferred name is tried
   // first for an unfiltered/friendly viewer or when m_forcePreferredDisplayName is set; it too
   // is either text or a tag. Serialization writes each string only when its tag is zero.
   char   *displayNameText;
   char   *preferredDisplayNameText;
   Int32   displayNameTag;
   Int32   preferredDisplayNameTag;
   // An INTEGER: unpackUpdate stores readInt(4) with no float conversion.
   Int32   m_replicatedValue;
   Int32   m_damagePartIndex;             // applyDamageMaterialOverride's part index
   Point3F m_shapeCenter;              // the primary shape's center (resolveCollisionImage); the 0x495 reply copies it

   // The Vector<Targeteur> uses block size 5 (0x4512b5); its destructor frees the array.
   Vector<Targeteur> m_trackedObjects;   // the Vector<Targeteur>: the same {id, type} element as the Vehicle's touch list (inc/ssTouchPair.h)

   // Damage: m_sustainableDamage and m_currentDamage are SimShape's (inherited);
   // the constructor stores 4000.0f / 0, acceptForwardedDamage adds into m_currentDamage and packUpdate
   // normalises it by m_sustainableDamage. On a ghost m_currentDamage holds the 0..1 fraction unpackUpdate multiplies
   // out of the byte by the TBYTE 1/254.

   DECLARE_PERSISTENT( StaticShape );
   StaticShape();
   ~StaticShape();

   // The event dispatcher slot (processEvent).
   bool processEvent( const SimEvent *ev );
   bool onSimEditEvent( const SimEditEvent *event );
   bool onSimTriggerEvent( const SimTriggerEvent *event );
   bool updateTrackedObjects( const TargeteurChangedEvent *event );
   bool runScanScript( const ScanEvent *event );
   // The typed SimMessageEvent arm; parent fallback is SimMovingShape's handler.
   bool onSimMessageEvent( const SimMessageEvent *event );
   // The friendly-fire rule.  Returns true unconditionally in the original code.
   bool handleDamageEvent( SimDamageEvent *ev );
   // Schedules the next burn tick, one second out.
   void postShapeDamageEvent( void );

   // this class's override of SimShape::acceptForwardedDamage
   // (`virtual void ...(const double)`), called by processEvent's 0x420 arm.
   virtual void acceptForwardedDamage( const double );

   // vtable: read, write and version are the first three virtuals.
   Error read( StreamIO &, int version, int user );
   Error write( StreamIO &, int version, int user );
   int   version();
   void  unpackUpdate( Net::GhostManager *, BitStream * );
   DWORD packUpdate( Net::GhostManager *, DWORD mask, BitStream * );

   // The type word of a static shape is 0x21060 / 0x31060 on server and ghost alike:
   //   0x60     SimContainer ctor (0x40) | SimShape ctor (0x20)
   //   0x1000   this ctor, after `&= ~4`
   //   0x20000  "no damage parent": onAdd, setDamageParent, clearDamageParent; cleared with 0x10000 on destruction
   //   0x10000  mission read (flags-byte bit 0x20 clear sets it), unpackUpdate, packUpdate, processArguments
   // updateSensorContacts queries mask 0x20000, so without the bit no shape is a contact.

   // onAdd.  The final string-interning tail is the
   // dictionary-define lookup.
   bool onAdd();
   // SimShape::setDamageParent/clearDamageParent.
   void setDamageParent( SimShapeGroupRep *io_pParent );
   void clearDamageParent();
   void shapeFlagsChanged();
   // The explosion/effect creation body.
   void spawnExplosion();
   // clears all three fire notify links before SimContainer::onRemove.
   void onRemove();
   void lookupFireEffect( Int32 slot );
   void markShapeDamagedOnce();
   void postBlastIfDamageThresholdMet();
   bool processArguments( int argc, const char **argv );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   void onDeleteNotify( SimObject *object );
   // The dispatcher: one helper per query type, the base for the rest.
   bool processQuery( SimQuery *query );
   bool buildRenderImageAndShadow( SimRenderQueryImage *query );
   bool buildCollisionImageAndAdvanceThreads( SimCollisionImageQuery *query );
   bool fillMinimalRenderQueryReplyIfVisible( SSVehicleStateQuery *reply );
   bool fillRenderQueryReplyIfVisible( SSTargetQueryReply *reply );
   bool copyTransformAndExtraVectorToRecord( SSMountNodeQuery *record );

   // SimTSShape lifecycle hooks. Resource teardown/construction and
   // animation parameter rebuilding are recovered.
   void unloadingResources();
   void loadedResources();
   void buildGeneratedPartInstance( ResourceManager *resourceManager );
   void animationParamsChanged();
   void playingAnimationsChanged( const UInt8 oldPlaying );

   // called after resource construction and by unpack.
   void resolveCollisionImage();
   // the shadow image's shape (live or hulk), its translucency and transform.
   void selectShadowImageShape();
   // the collision image's level from the shape's (or the hulk's) collide-faces flag.
   void refreshCollisionLevel();

   // Copies damage-state material `material` (0..3) over this shape's m_damagePartIndex material.
   void applyDamageMaterialOverride( Int32 material );

   // The original StaticShape vtable appends these after SimTSShape's 65 slots:
   // refreshes its six structure hook names, and the team setter stores the team byte then marks
   // mask 0x80000.
   virtual void refreshStructureScriptHooks();
   virtual void setTeamMask( Int32 team );

   // The server script executor, recovered as a member so the refresh is a virtual call
   // and the six sites pass only the actual explicit arguments.
   const char *runStructureScript( Int32 argc, char **fn, ... );

   // resolves a console script function for this shape, trying "<name>::<fn>", then
   // "<className>::<fn>", then "<fn>"; *result is a strnew'd copy of the first that exists, else null.
   void lookupScriptFunction( const char *fn, const char *name, char **result );

   // The console animation commands' StaticShape half (playAnimSequence / stopAnimSequence /
   // setAnimSequence in esBasePlugin.cpp).  Each rejects a sequence outside 0..NumParts-1 or
   // without a thread with a console line.
   void playAnimSequence( Int32 sequence, bool forward );   // forward -> m_parts[].m_flag, mask 0x10
   void stopAnimSequence( Int32 sequence );
   void setAnimSequence( Int32 sequence, float position );  // thread position, mask 0x800 << sequence
};


//=============================================================================================
// The damaged skin: applyDamageMaterialOverride. One of the four damage-state materials
// is copied over one entry of the shape's own material list, so a damaged part is repainted.
//
// The damage-material table holds the records; the 0x202 word that
// initDamageMaterialTable writes is a field of the first record.
//=============================================================================================

// The four damage-state material indices, named by colour (grey, yellow, red, black).
enum
{
   SS_DAMAGE_MAT_NONE      = 0,        // grey
   SS_DAMAGE_MAT_LIGHT     = 1,        // yellow
   SS_DAMAGE_MAT_HEAVY     = 2,        // red
   SS_DAMAGE_MAT_DESTROYED = 3         // black
};

// The two comparison constants: 0x3f28f5c3 and 0x3ea8f5c3.
#define SS_DAMAGE_THRESHOLD_HEAVY  0.66f
#define SS_DAMAGE_THRESHOLD_LIGHT  0.33f

// 1/254 and 254.0f -- unpackUpdate's and packUpdate's constants.
#define SS_DAMAGE_UNPACK_SCALE     ( 1.0L / 254.0L )   // LONG DOUBLE
#define SS_DAMAGE_PACK_SCALE       254.0f
#define SS_DAMAGE_PACK_BIAS        0.5f             // added before _ftol



#endif
