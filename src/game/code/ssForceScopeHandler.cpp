//
// ssForceScopeHandler.cpp -- the ForceScopeHandler scope list's three members: a unit of
// their own in the original, between SimCameraEdit's and InputConfig's.
//
#include <simBase.h>
#include <forceScopeHandler.h>

//---------------------------------------------------------------------------------------------
// ForceScopeHandler -- 0x5c bytes.  Vector constructed with block size 5, THEN the id is stored;
// the original constructor does them in that order.
//
// THE explicit `objects( 5 )` is gone and nothing changed by its going.  `objects` is now a
// VectorPtr<SimNetObject*> (see ssServerObjects.h for the descriptor evidence), and VectorPtr
// declares no constructors of its own -- so it cannot take a block size, and retyping the member
// looked at first like it would cost this line.  It does not: tVector.h:20 defines
// `VectorDefaultBlockSize = 5`, so the implicitly-generated VectorPtr default constructor passes 5
// to Vector<void*> anyway.  The block size is still 5, by the default rather than by the argument,
// and the construct-then-store-id order above is unaffected.
//
// That measurement is why the engine header was left alone.  Adding a forwarding constructor to
// VectorPtr in tVector.h -- an untouched original that Ts3 derives from in several places -- would
// have bought exactly nothing.
//
// (The constructor is inline in ssServerObjects.h: the original image has no function for it.)

//---------------------------------------------------------------------------------------------
// The scope list's three members, from the original bytes.  The list is read by the vehicle
// scope walk (ssVehicleScope.cpp: every entry is objectInScope'd); these
// are its writer and its two removers.
//
// processEvent -- a virtual.  A SimMessageEvent (0x401) whose message is a
// listed object takes the first match out and is consumed; no match, or any other type, goes to
// SimObject::processEvent.  The erase is Vector::erase(iterator)
// inlined: index = (p - array) / 4, memmove the tail down, decrement.
//
//@WRITTEN 0x0040d9cc ForceScopeHandler::processEvent
bool ForceScopeHandler::processEvent( const SimEvent *event )
{
   if( event->type == SimMessageEventType )
   {
      SimNetObject *object =
         (SimNetObject *) ( (const SimMessageEvent *) event )->message;
      for( int i = 0; i < objects.size(); i++ )
         if( object == objects[ i ] )
         {
            objects.erase( &objects[ i ] );
            return true;
         }
   }
   return Parent::processEvent( event );
}

// onDeleteNotify -- a virtual.  Every entry equal to the deleted object is erased; the index is
// not advanced past an erase (the jump skips the increment), so adjacent
// duplicates all go.  NO Parent::onDeleteNotify call: the original body makes none.
//
//@WRITTEN 0x0040da4c ForceScopeHandler::onDeleteNotify
void ForceScopeHandler::onDeleteNotify( SimObject *object )
{
   for( int i = 0; i < objects.size(); )
   {
      if( (SimObject *) objects[ i ] == object )
         objects.erase( &objects[ i ] );
      else
         i++;
   }
}

// forceScope.
// Callers: HercPlugin's forceScope / setOrbitCamera arms, the easy-camera poster
// drop pods and projectiles (inc/ssProjectile.h).  The expiry time is
// computed before the event is allocated (then `new 0x24`):
// SimMessageEvent::post's argument evaluation.  Its postEvent is SimObject's virtual with
// the bool clear.
//
//@WRITTEN 0x0040dac4 ForceScopeHandler::forceScope
void ForceScopeHandler::forceScope( SimNetObject *object, float timeout )
{
   objects.push_back( object );
   deleteNotify( object );
   SimMessageEvent::post( this, manager->getCurrentTime() + timeout, (int) object );
}
