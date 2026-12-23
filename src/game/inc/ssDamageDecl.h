#ifndef _SSDAMAGEDECL_H_
#define _SSDAMAGEDECL_H_

#include <tVector.h>

// The original Damage and the nested Damage::Component, and nothing else.  A header that only passes a
// Damage::Component around includes this instead of ssDamage.h, which also carries SSPodVector and the rest of the
// damage helpers (SSPodVector<void>::size() becomes a comdef in every object that includes it).  The nested type
// cannot be forward declared, so the whole class has to be visible here.  ESDamage, and with it the builder that
// names Vector<ComponentDefinition>, is in damage.h.

class SSArmorSubsystemRecord;
class SSProjectileDefinitionRecord;   // inc/ssProjectileDefinitionStore.h
struct SimDamageEvent;
class BitStream;
class ESDamage;
class ESShapeInstance;                    // damage.h

// The original Damage, 0xb4 bytes (RTTI: no base; Vector<CollisionImageProfile> and four VectorPtr<Component *>
// one after another).  The five vectors are the real tVector.h containers, so the object is no longer a
// plain struct: the constructor is the class's own, out of line, constructing them in declaration order.
class Damage
{
public:
   // The 8-byte { partId, object } record the slotVec holds (its type descriptor names
   // it Vector<Damage::CollisionImageProfile>): resolveEntryCrossReferences copies partId into
   // an entry's partId, and the repaint path reads the object through the entry's pairIndex.
   struct CollisionImageProfile
   {
      Int32  partId;
      ESShapeInstance *object;
   };

   // The 12-byte attached record { containee, cur, max } a Component's armor and attached list point
   // at (type descriptor: VectorPtr<Damage::Configuration *>); defined in ssDamage.h.
   class Configuration;

   // One part of the vehicle: the original 0x50-byte Damage::Component.
   class Component
   {
   public:
      enum { NoLinkedIndex = -1 };     // linkedIndex before the cross-reference pass finds a partner
      enum { NoTag = -1 };             // tag when the row has no name text
      enum { NoPair = -1 };            // pairIndex when the entry has no pair record
      enum { NoNode = -1 };            // nodeIndex when the entry has no shape node
      enum { NoMaterial = -1 };        // material when no face of the node gave one
      enum { NoLinkedCode = -1 };      // linkedCode when the entry links to none

      // The three original entry writers construct attached(5), then store these shared defaults
      // in this order.
      Component()
      {
         pairIndex = NoPair;
         queued = 0;
         curHits = 0.0f;
         repairCursor = 0;
         weight   = 0.0f;
         armor = 0;
         nodeIndex = NoNode;
         material = NoMaterial;
         displayText = 0;
         changed = 0;
      }

      Int32 key;                       // the entry's KIND (the TYPE code)
      int code;                        // THE CODE the walk switches on, not the key.
                                       // Regions/pool/servos/pilot/loadout: code == key.  Weapons:
                                       // 0x38 + mount index.  Read LIVE on the original 2026-09-23
                                       // (round1DeathRuleAndTaper): the four key-54 entries carry
                                       // codes 56, 57, 58, 59 and region 10 carries 10.
      // passes describeLoadoutItemTag's result through;
      // passes it to the text renderer.
      const char *displayText;
      Int32 linkedCode;                 // the code of the entry this one links to (-1: none)
      Int32 linkedIndex;               // index into the entry vector of that entry, -1 until
                                       //        resolved (resolveEntryCrossReferences);
                                       //        Damage::hitRegionKey climbs it as the parent
      Int32 tag;                     // the row's tag (SSEntryRec::typeTag)
      // maxHits and curHits are floats, but the original repair / destroy paths also move them as dwords
      // (two stores to the same member), which bcc32 does not
      // emit for a float assignment -- so the same four bytes are named twice, as the value and as the bits.
      float maxHits;
      float curHits;
      UInt8 queued;                    // the destroyed byte; see the decode below
      UInt8 changed;                 // OffEntryTouched
      Int32 partId;                  // field 0 of the entry's pair record (resolveEntryCrossReferences
                                       //        it stores pairs[ pairIndex * 2 ] here)
      Int32 pairIndex;               // index into the Damage's pair vector, -1 for none
      Int32 nodeIndex;                    // shape node index (CollisionSurface::part is matched to it)
      Int32 material;                // ctor -1; stores first non--1 face material
      Int32 repairCursor;                  // round-robin cursor of the repair path
      float weight;  // reset to 1.0f by the table's (stored as the dword 0x3f800000)
      Configuration *armor;      // an armour record {containee, cur, max}, 0 for none
      VectorPtr<Configuration *> attached; // five-block vector of attached-record pointers
   };

   Damage();
   ~Damage();

   // The vptr, emitted by the compiler.  Slot order is the original Damage table:
   virtual void refresh();
   virtual void applyNodeMaterialOverride( Component * ) {}
   virtual void apply( Component *entry, SSProjectileDefinitionRecord *ctx,
                       float amount, Int32 type, Int32 count );
   // An amount of damage straight to one entry: no projectile, type 0, once.
   void applyAmount( Component *entry, float amount ) { apply( entry, 0, amount, 0, 1 ); }
   virtual void repair( Component *entry, float *remaining, UInt8 filter );
   virtual void applyToEntry( Component *entry, float amount );
   virtual void destroyEntry( Component *entry );
   UInt8          isServer;           // ctor writes 0 (SSEntryTable::weightsClean)
   UInt8          isLocal;           // ctor writes 0
   UInt8          dirty;          // ctor writes 1; set => the table's refresh runs first
   bool           anyChanged;        // "something moved"
   Vector<CollisionImageProfile>       slotVec;
   VectorPtr<Component *>    regionVec;    // the region view (key < 0x37 entries); ctor, dtor (Vector<void*>)
   VectorPtr<Component *>    entryVec;     // ALL entries; the array is the one findEntryByCode indexes
   VectorPtr<Component *>    destroyedVec; // the destroyed queue
   VectorPtr<Component *>    restoredVec;  // the restored queue
   Int32          changedCount;        // ctor writes 0
   UInt8          codeTableDirty;           // ctor writes 1
   UInt8          slotByCode[ 83 ];   // entry slot by damage key, 0xff when unmapped (rebuilt while codeTableDirty)
   SSArmorSubsystemRecord *armorRecord;  // ctor writes 0; the vehicle ctor later points it at the armor record, which SSArmorSubsystemRecord::applyWeaponSpreadModifiers receives
   void printArmorAndShieldStatus( class CMDConsole *console, class SimManager *manager );   // non-virtual: the dumpDamage console command's printer

   // Non-virtual members, called on the ESDamage embedded in a Vehicle or Turret.
   Int32 hitRegionKey( SimDamageEvent *ev, Int32 want );
   bool  applyDamageToNodeParts( SimDamageEvent *ev, Int32 partId, float coneFactor );
   UInt8 resetWeaponChargeState( UInt8 filter, float amount );
   void  appendShapeNodePair( Int32 partId, ESShapeInstance *shape );
   void  linkShapeNode( Component *entry );
   void *createShapeRuntimeNode( Int32 code, Int32 kind, Int32 tag, float hitPoints, Int32 linkToCode,
                                 const char *displayText );
   void  removeEntryByCode( Int32 code );
   void  collectEntriesInCodeRange( Int32 lo, Int32 hi, Vector<int> *out );
   void  collectCodesAbove0x3f( Vector<int> &out );
   bool  isKeyMapped( Int32 code );
   void setArmorRecord( SSArmorSubsystemRecord *r ) { armorRecord = r; }   // an inline setter taking a pointer: the Vehicle constructor spills and reloads the argument
   Component * findEntryByCode( Int32 code );
   float hasEntryWithCode( Int32 code );
};


#endif
