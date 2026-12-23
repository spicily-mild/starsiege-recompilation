//
// ssInitializeServer.cpp -- initializeServer(), recovered from Starsiege.exe.
//
// This replaces the empty `void initializeServer(){}` stub that this tree carries in
// MissionLighting.cpp under #else // Starsiege.
//
// Grounding.  The console command `initializeServer` is server command id 0; its handler at
// is nothing but a call and a jump to the shared exit, so the body is the C++ free
// function itself and the command is a bare wrapper around it.
//
// The whole function is 720 bytes.  Reading only its prologue -- which is a manager fetch, one
// allocation and a vtable store -- supports at least three different and mutually contradictory
// accounts of what it does, and I produced all three before reading the rest of it.
//
// Order matters and is preserved exactly: the tag dictionary is constructed first but registered
// After the timer set, and the container type mask is set in the middle of the bounding-box setup
// rather than with the other initialisation.  Neither is how one would write it fresh.
#include <simBase.h>
#include <simGame.h>
#include <simGuiCanvas.h>
#include <m_box.h>
#include <forceScopeHandler.h>
#include <SimPlaceContainer.h>
#include <simConsoleEvent.h>
#include <simPreLoadManager.h>
#include <simExplosion.h>
#include <simEv.h>

//---------------------------------------------------------------------------------------------
// SSTimerSet -- 0x80 bytes.  SimSet's constructor is called with own = false.
SSTimerSet::SSTimerSet( SimTime interval, SimObjectId objectId ) :
   SimSet( false )
{
   id = objectId;

   timerInterval = interval;
   fullSet = 0;
   doubleSet = 0;
   fixedSet = 0;
}

void SSTimerSet::setFullSetMasks( Int32 a, Int32 b )
{
   fullSetTypeMask = a;
   fullSetExcludeMask = b;
}

void SSTimerSet::setDoubleSetMasks( Int32 a, Int32 b )
{
   doubleSetTypeMask = a;
   doubleSetExcludeMask = b;
}

//---------------------------------------------------------------------------------------------
// The three sub-SETS. Until this was transcribed the rebuild's SSTimerSet was a bare SimSet: it
// replaced the engine's SimTimerSet at id 12 and then never posted a time event, so nothing in the
// server's timer set ever ticked -- measured: a herc added to it (size 9 -> 10) received no
// SimTimerEvent in a 60 s run. The original class holds no members itself; addObject routes each
// object into one of three 0x64-byte SimSet subclasses by its type mask, and those
// post SimTimeEvent (0x400) to themselves and deliver SimTimerEvent (0x40a) to members.
//
// All three onAdds are byte-identical but for the vtable:
// post a SimTimeEvent at manager time + this's interval, then SimSet::onAdd.  The event each processEvent
// hands its members: time = manager time, timerId = this's timer id, timerInterval = per class below.
// Manager time is the event-queue clock (getCurrentTime); targetTime is the manager's other time member -- SimManager::
// advanceToTime stores its argument there.
//---------------------------------------------------------------------------------------------
// The three sub-sets are SSTimerSet's own nested classes in the original image (descriptors FixedSet,
// DoubleSet FullSet; each 0x64 bytes, base SimSet directly -- there is no shared
// intermediate class).  Each therefore carries the interval and its own onAdd.
// The member loop below is written out in each processEvent: the original bodies carry it inline (the
// SimTimerEvent construction included) and no shared helper exists.
//
// FullSet, processEvent: Catch up in one event.  While the next
// firing would still be behind the target time, the interval is accumulated and the firing time
// advanced; one event carries the accumulated interval, and the repost is one interval past it.
class SSTimerSet::FullSet : public SimSet
{
   typedef SimSet Parent;
  public:
   SimTime interval;                                  // the owner's interval at creation

   FullSet( SimTime i ) : SimSet( false ), interval( i ) { }

   bool onAdd();
   bool processEvent( const SimEvent *event );
};

// DoubleSet, processEvent: When behind, tick at twice the interval.
// behind = manager time + interval < targetTime; the event carries 2.0 x interval
// (the constant 0x40000000) and the repost is 2 x interval ahead; else x1.
class SSTimerSet::DoubleSet : public SimSet
{
   typedef SimSet Parent;
  public:
   SimTime interval;                                  // the owner's interval at creation

   DoubleSet( SimTime i ) : SimSet( false ), interval( i ) { }

   bool onAdd();
   bool processEvent( const SimEvent *event );
};

// FixedSet, processEvent: the engine SimTimerSet's rule, unchanged.
class SSTimerSet::FixedSet : public SimSet
{
   typedef SimSet Parent;
  public:
   SimTime interval;                                  // the owner's interval at creation

   FixedSet( SimTime i ) : SimSet( false ), interval( i ) { }

   bool onAdd();
   bool processEvent( const SimEvent *event );
};

// Forget a sub-set that is going away, then SimObject's --
// NOT SimSet's, which would search this set's own (empty) member list.
void SSTimerSet::onDeleteNotify( SimObject *object )
{
   if( object == fullSet )
      fullSet = 0;
   else if( object == doubleSet )
      doubleSet = 0;
   else if( object == fixedSet )
      fixedSet = 0;
   SimObject::onDeleteNotify( object );
}

// ensureSetAndApplyMask.  Each arm: create on first use (new 0x64, SimSet(own = false),
// the interval = this->interval), manager->addObject (a virtual), this->deleteNotify(sub).
//@ 0x00462d50
SimSet *SSTimerSet::ssEnsureSubSet( UInt32 mask )
{
   if( ( fullSetTypeMask & mask ) != 0 && ( fullSetExcludeMask & mask ) == 0 )
   {
      if( !fullSet )
      {
         fullSet = new FullSet( timerInterval );
         manager->addObject( fullSet );
         deleteNotify( fullSet );
      }
      return fullSet;
   }
   if( ( doubleSetTypeMask & mask ) != 0 && ( doubleSetExcludeMask & mask ) == 0 )
   {
      if( !doubleSet )
      {
         doubleSet = new DoubleSet( timerInterval );
         manager->addObject( doubleSet );
         deleteNotify( doubleSet );
      }
      return doubleSet;
   }
   if( !fixedSet )
   {
      fixedSet = new FixedSet( timerInterval );
      manager->addObject( fixedSet );
      deleteNotify( fixedSet );
   }
   return fixedSet;
}

// A virtual: the object goes into the sub-set its type mask selects.
//@ 0x00462e70
SimObject *SSTimerSet::addObject( SimObject *object )
{
   return ssEnsureSubSet( object->getType() )->addObject( object );
}

// The delete-notify virtual.  The original loop walks the OBJECT's delete-notify list (the sets that hold
// it have registered themselves there) and removes it from the first of the three sub-sets it finds.
//@WRITTEN 0x00462ea0 SSTimerSet::removeObject
void SSTimerSet::removeObject( SimObject *object )
{
   SimObjectList &list = object->deleteNotifyList;
   for( int i = 0; i < list.size(); i++ )
   {
      SimObject *set = list[ i ];
      if( set == fullSet )
      {
         fullSet->removeObject( object );
         return;
      }
      if( set == doubleSet )
      {
         doubleSet->removeObject( object );
         return;
      }
      if( set == fixedSet )
      {
         fixedSet->removeObject( object );
         return;
      }
   }
}

// The onAdd virtual.  If another set already holds this id, adopt its members (through the
// routing addObject), remove and delete it; then SimSet::onAdd.  The original loop has
// no null test on the found set (only `cmp this, found`); the delete keeps its own.
bool SSTimerSet::onAdd()
{
   SimSet *old = dynamic_cast<SimSet *>( manager->findObject( getId() ) );
   if( old != this )
   {
      for( int i = 0; i < old->size(); i++ )
         addObject( (*old)[ i ] );
      manager->unregisterObject( old );              // call = SimManager::unregisterObject (removes its pending events)
      delete old;
   }
   return Parent::onAdd();
}

//---------------------------------------------------------------------------------------------
// The sub-sets' members are out of line, after SSTimerSet's (in class order):
// inline in the class bodies, the virtual tables come out FixedSet first and SimTimeEvent and
// SimTimerEvent last, where the original _DATA has SimTimerEvent, SimTimeEvent, FixedSet, DoubleSet,
// FullSet, SSTimerSet.
bool SSTimerSet::FullSet::onAdd()
{
   SimTimeEvent::post( this, manager->getCurrentTime() + interval );
   return SimSet::onAdd();
}

bool SSTimerSet::FullSet::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimTimeEventType:
      {
      const SimTime target = manager->getTargetTime();
      SimTime acc = interval;
      SimTime t   = manager->getCurrentTime();
      while( t + interval < target )
      {
         acc = interval + acc;
         t   = interval + t;
      }
      SimTimerEvent ev;                                          // inline in the original body: SubSet has no helper
      ev.time          = manager->getCurrentTime();
      ev.timerId       = getId();
      ev.timerInterval = acc;
      for( int i = 0; i < objectList.size(); i++ )                // re-reads count and array every pass
         objectList[ i ]->processEvent( &ev );
      SimTimeEvent::post( this, t + interval );
         return true;
      }
   }
   return Parent::processEvent( event );
}

bool SSTimerSet::DoubleSet::onAdd()
{
   SimTimeEvent::post( this, manager->getCurrentTime() + interval );
   return SimSet::onAdd();
}

bool SSTimerSet::DoubleSet::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimTimeEventType:
      {
      const bool behind = manager->getCurrentTime() + interval
                          < manager->getTargetTime();
      SimTimerEvent ev;                                          // inline in the original body: SubSet has no helper
      ev.time          = manager->getCurrentTime();
      ev.timerId       = getId();
      ev.timerInterval = behind ? 2.0f * interval : interval;
      for( int i = 0; i < objectList.size(); i++ )                // re-reads count and array every pass
         objectList[ i ]->processEvent( &ev );
      if( behind )
         SimTimeEvent::post( this, 2.0f * interval + manager->getCurrentTime() );
      else
         SimTimeEvent::post( this, manager->getCurrentTime() + interval );
         return true;
      }
   }
   return Parent::processEvent( event );
}

bool SSTimerSet::FixedSet::onAdd()
{
   SimTimeEvent::post( this, manager->getCurrentTime() + interval );
   return SimSet::onAdd();
}

bool SSTimerSet::FixedSet::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimTimeEventType:
      {
      SimTimerEvent ev;                                          // inline in the original body: SubSet has no helper
      ev.time          = manager->getCurrentTime();
      ev.timerId       = getId();
      ev.timerInterval = interval;
      for( int i = 0; i < objectList.size(); i++ )                // re-reads count and array every pass
         objectList[ i ]->processEvent( &ev );
      SimTimeEvent::post( this, manager->getCurrentTime() + interval );
         return true;
      }
   }
   return Parent::processEvent( event );
}
