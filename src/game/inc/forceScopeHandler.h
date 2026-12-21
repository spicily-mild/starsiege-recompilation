//
// forceScopeHandler.h -- the server-side objects that initializeServer() constructs.
//
// These four classes are Starsiege additions: they exist in the original image but not anywhere in
// this Tribes-era source tree, so every declaration below is recovered from Starsiege.exe rather
// than copied.  Each one is pinned by three independent facts -- the size passed to operator new,
// the vtable address stored by the constructor, and the class name read out of the Borland RTTI
// record that the vtable's scalar deleting destructor belongs to.
//
//   class                original size   vtable        RTTI name via dtor
//   SimTagDictionary     0x4c (76)    SimTagDictionary
//   ForceScopeHandler    0x5c (92)    ForceScopeHandler
//   Database             0x44c (1100)    Database
//   SSTimerSet           0x80 (128)    SSTimerSet
//
// The sizes are the check that makes this more than a guess: each class's fields, laid out on top
// of the base recovered from the base constructor's own stores, add up to exactly the number of
// bytes the original code allocates.  SimObject is 0x4c and SimSet is 0x60, both measured from
// their constructors (Vector<> is 16 bytes, from SimObject's two inline Vector(5) calls).
//
// Naming discipline: where a field's purpose is not established by the disassembly it is named for
// Its offset, exactly as  Inventing a plausible name for a field whose meaning is
// unknown is how a wrong reading gets locked in.
//
#ifndef _SSSERVEROBJECTS_H_
#define _SSSERVEROBJECTS_H_

#include <simBase.h>
#include <simTagDictionary.h>
#include <simNetObject.h>

//---------------------------------------------------------------------------------------------
// Well-known object ids.
//
// Both sit far above the Darkstar block in simEvDcl.h (which runs SimIdRange+0 .. SimIdRange+31,
// i.e. 1..32) and neither has a name anywhere in this tree.  They are named here for the class
// that claims them in its constructor, which is the only thing the binary actually establishes.
//
#define SimDatabaseObjectId            640      // 0x280, stored by Database::Database
#define SimForceScopeHandlerId         649      // 0x289, stored by ForceScopeHandler::ForceScopeHandler

//---------------------------------------------------------------------------------------------
// The container type mask is SimExplosion::defaultFxObjectType (simExplosion.h): initializeServer() sets it to
// BIT(30) and every container construction path ORs it into SimObject::type.

//---------------------------------------------------------------------------------------------
// SimTagDictionary is NOT declared here: this tree already has it, in inc/simTagDictionary.h, as a
// SimObject subclass carrying only static members.  That gives it sizeof(SimObject) == 0x4c and an
// implicit default constructor, which is exactly the 0x4c allocation and bare base-constructor call
// the original initializeServer makes -- so the existing class already matches and re-declaring it
// was duplication, not recovery.
//
// It is worth recording why it looked missing: the search was `class SimTagDictionary`, and the
// declaration reads `class dllapi SimTagDictionary`.  A too-narrow grep reported three of these
// four classes as absent when one was already present.
//
// The original constructor notably does NOT set an id, even though SimDefaultTagDictionaryId (26)
// exists, so the id is assigned later and must not be set at construction.

//---------------------------------------------------------------------------------------------
// SimObject + one pointer vector, constructed with a block size of 5 (the same block size
// SimObject uses for its own two notify lists).  Claims id 649.
//
// The element type is SimNetObject*, measured -- and this is a type recovery, not a bug fix.
// Nothing here was misbehaving and no size check could have found it, which is what makes it worth
// recording carefully. The original tpcDtorCount is 10 and decodes as 1 + SimObject(7) +
// VectorPtr<SimNetObject *>. The member's TYPE NAME is spelled out in the original
// destructible-member list; it is read there, not inferred from the count.
//
// Why the count differed by one, and why that is not ownership.  VectorPtr<T> is declared
// `template <class T> class VectorPtr : public Vector<void*>` (Core/inc/tVector.h:481).  It adds no
// data member and no destructor of its own -- it is a type-safe wrapper supplying typed iterators
// over Vector<void*>.  So it costs one extra class layer in the count (1 for itself + 1 for the
// Vector<void*> base = 2, against a plain Vector<T>'s 1) and nothing else.  It does NOT mean the
// vector destroys its elements: no destructor runs on the pointees either way.
//
// So this change must not move anything:
// sizeof(VectorPtr<T>) == sizeof(Vector<void*>) == sizeof(Vector<SimObject*>) == 0x10, and the
// class stays 0x5c on both sides.
//
// What it buys: the element type is the recovered fact.  These are SimNetObject pointers, not bare
// SimObjects -- which fits the class's name, "scope" being a network-visibility concept, and which
// the previous note ("purpose not established beyond being a pointer vector") could not say.
class ForceScopeHandler : public SimObject
{
   typedef SimObject Parent;

  public:      // (public 2026-10-15: ssVehicleScope.cpp walks it as the original code does)
   VectorPtr<SimNetObject*> objects;   // measured, original dtMember list

  public:
   // Inline: the original image has no constructor function for this class; initializeServer carries the
   // body expanded in place (SimObject ctor, vtable, objects(5), then the id).
   ForceScopeHandler() { id = SimForceScopeHandlerId; }

   // PS20.  The three members the original and its callers add to SimObject's.
   // Declarations only: no data member is added, the class stays 0x5c.
   bool processEvent( const SimEvent *event );
   void onDeleteNotify( SimObject *object );
   // Append, deleteNotify, and a SimMessageEvent back to this
   // object `timeout` seconds from now that takes the entry out again.
   void forceScope( SimNetObject *object, float timeout );

   static ForceScopeHandler *find( SimManager *manager )
   {
      return (ForceScopeHandler *) manager->findObject( SimForceScopeHandlerId );
   }
};

// Layout-NEUTRALITY, asserted.  The first two terms are the point of the assertion: they say the
// retyping did not move the member or resize the object.  The third pins the member's own width, so
// a wrapper that ever grew a data member is named directly rather than showing up as a wrong total.

//---------------------------------------------------------------------------------------------
// SimObject + a flat 256-entry pointer table, zeroed by the constructor.  Claims id 640.
//
// 0x4c + 256*4 == 0x44c, exactly the size the original code allocates, which is what identifies the
// trailing region as 256 dwords rather than some other shape.  Unrelated to the nested
// Debris::Database / Explosion::Database in this tree, which derive from SimContainerDatabase.
//
// The table is a 256-bucket chained hash, not an opaque array: findDataStoreEntry
// indexes it with `objectId & 0xff` and walks a `next` chain.  It backs the console
// commands dataStore, dataRetrieve and dataRelease; see ssDataStore.cpp for each routine.
class Database : public SimObject
{
   typedef SimObject Parent;

  public:
   enum { TableSize = 256 };

   // objectId, key, value, next -- the four dwords the original routines read.
   struct Entry
   {
      int    objectId;
      char  *key;
      char  *value;
      Entry *next;
   };

  protected:
   Entry *table[TableSize];            // zeroed on construction

   Entry *find( int objectId, const char *key );

  public:
   Database();
   ~Database();

   void        set( int objectId, const char *key, const char *value );
   void        release( int objectId, const char *key );
   const char *get( int objectId, const char *key );

   virtual void onDeleteNotify( SimObject *object );
};

//---------------------------------------------------------------------------------------------
// SimSet subclass holding a timer interval.  Constructed as SSTimerSet(interval, id); because
// SimTime is a float and Borland's -pr fastcall passes only integral/pointer arguments in
// registers, the float goes on the stack and the id takes a register -- which is exactly the
// a push of 0x3d088888 and a load of 0xc at the call site, and is why the argument order reads backwards
// from the register convention.
class SSTimerSet : public SimSet
{
   typedef SimSet Parent;

  protected:
   SimTime timerInterval;
   // Three members are the SUB-SETS: FullSet, DoubleSet, FixedSet, created on
   // demand by ensureSetAndApplyMask (vtables)
   // and cleared by onDeleteNotify.
   SimSet *fullSet;                    // zeroed
   SimSet *doubleSet;                  // zeroed
   SimSet *fixedSet;                   // zeroed

   // Set by initializeServer immediately after construction, via two 2-argument setters that the
   // original image keeps as separate out-of-line functions. They ARE type
   // masks: routes an object by `mask & obj->type` -- 70 set and 74 clear -> FullSet;
   // else 78 set and 7c clear -> DoubleSet; else FixedSet.
   Int32 fullSetTypeMask, fullSetExcludeMask;
   Int32 doubleSetTypeMask, doubleSetExcludeMask;

   SimSet *ssEnsureSubSet( UInt32 typeMask );

   // The three sub-sets are nested classes of the original SSTimerSet (RTTI names SSTimerSet::FixedSet
   // SSTimerSet::FixedSet, SSTimerSet::DoubleSet, SSTimerSet::FullSet); defined in ssInitializeServer.cpp.
   class FullSet;
   class DoubleSet;
   class FixedSet;

  public:
   SSTimerSet(SimTime interval, SimObjectId id);

   void setFullSetMasks(Int32 a, Int32 b);
   void setDoubleSetMasks(Int32 a, Int32 b);

   // The original overrides.  The set itself never holds a member: every add is
   // routed into a sub-set, and the sub-sets are what post and deliver SimTimerEvent.
   bool onAdd();
   void onDeleteNotify( SimObject *object );
   SimObject *addObject( SimObject *object );
   void removeObject( SimObject *object );
};

#endif // _SSSERVEROBJECTS_H_
