//
// oneShotScoper.cpp -- OneShotScoper and the debris
// constructor that Turret::shedMountDebris / Vehicle::shedMountDebris call.
//
// This file used to close nine unresolved externals of ssSelectionSet.obj with adapters
// (ssSsGetMountWorldTransform, ssSsSimDebrisCtor, ssSsSetVec3Field194, ssSsApplyImpulse,
// ssSsManagerAddObject, ...).  Both shed functions now call the real members and functions
// directly -- SimDebris::SimDebris, SimDebris::setShape, SimMovement::setPosition /
// setLinearVelocity / applyImpulse / setAngulerVelocity, m_mul, Weapon::getMountWorldTransform
// and SimSet::addObject -- so the adapters are gone.
//
#include <sim.h>
#include <ml.h>
#include <new.h>

#include <m_mul.h>
#include <simBase.h>
#include <simMovement.h>
#include <simNetObject.h>
#include <simdebris.h>

#include <ssMountNode.h>
#include <simEv.h>
#include <simExplosion.h>
#include <bitstream.h>
#include <netGhostManager.h>
#include <oneShotScoper.h>
#include <ssSelectionSet.h>


//=================================================================================================
// OneShotScoper -- persistent tag 273 (base SimNetObject; inc/ssOneShotScoper.h).
//=================================================================================================

OneShotScoperList gOneShotScopers;

// The persistent create: SimNetObject, object = 0, nothing else (kind and at are left
// as the allocator gave them, as in the original; a ghost's unpackUpdate writes kind before any read).

// Four bodies (kinds 0 to 3), identical but
// for the literal stored in the record.  The float triple is copied as dwords (integer moves).
//@ 0x00459aa8
OneShotScoper::OneShotScoper( SimExplosion *explosion, const Point3F &in_at )
{
   object = explosion;
   at     = in_at;
   kind    = KindExplosion;
   netFlags.set( Ghostable );
}

//@ 0x00459ae4
OneShotScoper::OneShotScoper( SimExplosionCloud *cloud, const Point3F &in_at )
{
   object = cloud;
   at     = in_at;
   kind    = KindExplosionCloud;
   netFlags.set( Ghostable );
}

//@WRITTEN 0x00459b24 OneShotScoper::OneShotScoper
OneShotScoper::OneShotScoper( SimDebris *debris, const Point3F &in_at )
{
   object = debris;
   at     = in_at;
   kind    = KindDebris;
   netFlags.set( Ghostable );
}

//@ 0x00459b64
OneShotScoper::OneShotScoper( SimDebrisCloud *cloud, const Point3F &in_at )
{
   object = cloud;
   at     = in_at;
   kind    = KindDebrisCloud;
   netFlags.set( Ghostable );
}

// the carried object is deleted (its deleting destructor, flag 3), then
// the SimNetObject/SimObject chain (the ghosts Vector).
OneShotScoper::~OneShotScoper()
{
   delete object;
}

// type 0x401 (SimMessageEventType) -> manager->deleteObject( this )
// (the deferred delete), true; anything else -> SimObject::processEvent.
//@WRITTEN 0x00459bf0 OneShotScoper::processEvent
bool OneShotScoper::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         return deleteSelf();
   }
   return SimObject::processEvent( event );
}

// SimObject::processQuery, nothing else.
//@WRITTEN 0x00459c08 OneShotScoper::processQuery
bool OneShotScoper::processQuery( SimQuery *query )
{
   return SimObject::processQuery( query );
}

// SimNetObject::onAdd; false -> false.  Append to the global list.  Not a ghost: post a
// SimMessageEvent (message -1) at manager time + 0.16667f through this->postEvent: the scoper's lifetime.
//@WRITTEN 0x00459c10 OneShotScoper::onAdd
bool OneShotScoper::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   gOneShotScopers.push_back( this );
   if( !isGhost() )
   {
      SimMessageEvent::post( this, manager->getCurrentTime() + 0.16667f, -1 );
   }
   return true;
}

// swap-remove from the list (the last entry moves into the hole, count - 1 if > 0),
// then SimNetObject::onRemove.
//@WRITTEN 0x00459cec OneShotScoper::onRemove
void OneShotScoper::onRemove()
{
   for( int i = 0; i < gOneShotScopers.size(); i++ )
      if( gOneShotScopers[ i ] == this )
      {
         gOneShotScopers[ i ] = gOneShotScopers[ gOneShotScopers.size() - 1 ];
         gOneShotScopers.decrement();
         break;
      }
   Parent::onRemove();
}

// the deferred delete of this object by its manager (SimManager::deleteObject),
// true.  A function of its own in the original image -- processEvent calls it.
//@WRITTEN 0x00459d30 OneShotScoper::deleteSelf
bool OneShotScoper::deleteSelf()
{
   manager->deleteObject( this );
   return true;
}

// getClass sits between deleteSelf and packUpdate; the registration follows.
IMPLEMENT_PERSISTENT_TAG( OneShotScoper, OneShotScoperPersTag );

// writeInt( kind, 2 ), then the carried object's own packUpdate (a virtual) with the
// same manager, mask and stream; returns 0, whatever the object answered.
//@WRITTEN 0x00459d48 OneShotScoper::packUpdate
DWORD OneShotScoper::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   stream->writeInt( kind, 2 );
   object->packUpdate( gm, mask, stream );
   return 0;
}

// readInt( 2 ) -> kind; build the client's effect object by kind, let it read the rest
// of the record (a virtual), and add it to the ghost manager's manager (its addObject virtual).
// The scoper keeps no pointer to it (object stays the persistent create's 0).  Unchecked
// allocations, as in the original (a null would be dispatched on).
// The scope loops.  Both original scope builders end with a walk of the scoper list
// (the end pointer is RE-COMPUTED from the count every pass):
//   eligible = ( netFlags & 0x100 Ghostable ) && !( netFlags & 0x40 ScopeAlways )
//   d = scoper position - cam->pos;  r2 = dot( d, d )
//   Vehicle:  r2 > 250000.0f -> skip; else in scope when
//                        dot( d, cam->orientation ) > 0.0f, or
//                        when r2 < 900.0f
//   DummyScopeObject:  in scope when r2 <= 250000.0f
// A NaN r2 passes the 250000 test -- reproduced by writing the skip as `r2 > limit`.
static inline float dotProduct( const Point3F &a, const Point3F &b )
{
   return a.x * b.x + a.y * b.y + a.z * b.z;
}

//@WRITTEN 0x00459d80 OneShotScoper::unpackUpdate
void OneShotScoper::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   // 2 bits, so the four cases are all the values.  The original body carries the whole
   // construct / unpack / add sequence in each case (no shared tail) and tests the kind as
   // a chain of decrement-and-branch tests.
   kind = stream->readInt( 2 );
   switch( kind )
   {
      case KindExplosion:
         {
         SimNetObject *made = new SimExplosion( -1, -1 );
         made->unpackUpdate( gm, stream );
         gm->getManager()->addObject( made );
         }
         break;
      case KindExplosionCloud:
         {
         SimNetObject *made = new SimExplosionCloud();
         made->unpackUpdate( gm, stream );
         gm->getManager()->addObject( made );
         }
         break;
      case KindDebris:
         {
         SimNetObject *made = new SimDebris( -1, -1, 0.0f, false );
         made->unpackUpdate( gm, stream );
         gm->getManager()->addObject( made );
         }
         break;
      case KindDebrisCloud:
         {
         SimNetObject *made = new SimDebrisCloud();
         made->unpackUpdate( gm, stream );
         gm->getManager()->addObject( made );
         }
         break;
   }
}
