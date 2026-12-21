//
// RTTI descriptor: name "OneShotScoper", sizeof 0x7c, SimNetObject its only
// base.  Persistent tag 0x111 = 273 (static init: AbstractTaggedClass,
// tag = 0x111, linkTag, convertClassName of the typeid) -- getClass answers that
// record, so getGhostTag reads 273 where a bare SimNetObject reads 0 and faults.
//
// What it is, read from its bodies: a server-side carrier that
// ghosts ONE client-only effect object (explosion 0, explosion cloud 1, debris 2, debris cloud 3) to
// the clients in whose scope it falls (buildScopeAndCameraInfo walks the
// global list onAdd maintains), and deletes itself 0.16667 s after it is added.
//
// Vtable, the slots this class owns (the rest are SimNetObject's / SimObject's):
//    getClass     ~OneShotScoper   processEvent
//    processQuery onAdd           onRemove
//    packUpdate   unpackUpdate
#ifndef _SSONESHOTSCOPER_H_
#define _SSONESHOTSCOPER_H_

#include <simNetObject.h>
#include <tVector.h>

class SimDebris;
class SimDebrisCloud;
class SimExplosion;
class SimExplosionCloud;

#define OneShotScoperPersTag           (273)

class OneShotScoper : public SimNetObject
{
   typedef SimNetObject Parent;
public:
   SimNetObject *object;          // the effect object carried; deleted with the scoper
   Point3F       at;              // copied member-wise
   enum Kind { KindExplosion = 0, KindExplosionCloud = 1, KindDebris = 2, KindDebrisCloud = 3 };
   Int32         kind;            // a Kind: which effect object is carried

   OneShotScoper() { object = 0; }                                   // inline: the persistent create expands it (kind and at stay as allocated)
   // The original image has four constructors differing only in the literal stored in the record -- kind 0 (an
   // explosion), 1 (an explosion
   // cloud), 2 (debris) and 3 (a debris cloud) -- i.e. one overload per carried class.  Only the debris one
   // is written.
   OneShotScoper( SimExplosion *explosion, const Point3F &at );
   OneShotScoper( SimExplosionCloud *cloud, const Point3F &at );
   OneShotScoper( SimDebris *debris, const Point3F &at );
   OneShotScoper( SimDebrisCloud *cloud, const Point3F &at );
   ~OneShotScoper();

   bool  processEvent( const SimEvent *event );
   bool  deleteSelf();                                               // (called by processEvent, not virtual)
   bool  processQuery( SimQuery *query );
   bool  onAdd();
   void  onRemove();
   DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream );
   void  unpackUpdate( Net::GhostManager *gm, BitStream *stream );

   DECLARE_PERSISTENT( OneShotScoper );
};

// The global list's type.  The list itself, gOneShotScopers (count,
// capacity and array) is defined in oneShotScoper.cpp and declared by the two scope
// builders' units: every added scoper, appended by onAdd, swap-removed by onRemove.  The header names
// only the type, so a unit that includes it without using the list (turret.cpp) emits the instance,
// as the original's turret unit does.
typedef Vector< OneShotScoper * > OneShotScoperList;

#endif
