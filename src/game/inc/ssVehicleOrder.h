//
// ssVehicleOrder.h -- Vehicle::Order and its four subclasses, the records in the vehicle's order list.
// Separate from ssSquadOrder.h so the TUs that only need the squad-command event do not pull in the Vehicle class.
//
#ifndef _SSVEHICLEORDER_H_
#define _SSVEHICLEORDER_H_

#include <ssVehicleClass.h>
#include <ssSquadOrder.h>

//---------------------------------------------------------------------------------------------
// Vehicle::Order and its four subclasses. They live in the vehicle's order vector (Vector<Order*>:
// count, data), which inc/ssSubsysSensor.h (OffCmdVector754, kind field) and
// popOwnerCommandEntry also read. The classes have no destructor; the two virtual slots are [0] accept
// (returns a byte) and [1] execute (takes an argument), and Order's slot 1 is pure (RTL_pureVirtualCalled).
//---------------------------------------------------------------------------------------------
class Vehicle::Order
{
  public:
   Vehicle *owner;                       // set by runGuardedCallback
   Int32    kind;                        // 2 attack, 4 guard, 8 formation, 0x20 retreat

   // slot 0: append to the owner's order list.  Defined in the class, so it is an inline virtual: the
   // compiler emits it out of line with the module's template instances, and push_back stays an out-of-line call.
   virtual bool accept()
   {
      owner->orderList.push_back( this );
      return true;
   }
   virtual void execute( Int32 arg ) = 0;   // slot 1
};

class Vehicle::OrderAttack : public Vehicle::Order
{
  public:
   Int32  targetId;
   UInt32 reserved[ 2 ];                   // never written by the queue arm
   float  heading;                       // queue arm stores integer 0; execute latches it

   virtual bool accept();
   virtual void execute( Int32 arg );
};

class Vehicle::OrderFormation : public Vehicle::Order
{
  public:
   Int32 targetId;                       // -> owner's target id
   Int32 formation;                      // -> owner's formation (index into the formation table)
   Int32 slot;                           // -> owner's slot

   virtual bool accept();
   virtual void execute( Int32 arg );
};

// A fifth order record between OrderFormation and OrderGuard in the image (accept, execute).  Nothing in the
// image makes one (no constructor, no vtable), so its kind and its name are not recovered: it is named for what execute does with it.
class Vehicle::OrderAlignHeading : public Vehicle::Order   // sizeof 0x18 by the fields it reads
{
  public:
   Int32 targetId;                       // the object whose heading is taken
   float formation;                      // index into the formation table, as a float
   Int32 slot;                           // which of the formation's heading offsets

   virtual bool accept();
   virtual void execute( Int32 arg );
};

class Vehicle::OrderGuard : public Vehicle::Order
{
  public:
   Int32    targetId;
   Point3F  point;
   BitSet16 chatterFlags;                // ctor 0, bit 0 = "chatter already said"
   UInt16   padding;
   Int32    lastGroupId;                 // id of the group target last cycled (0 = none)
   Int32    memberIndex;                 // group member index; the point branch keeps a GetTickCount cookie here

   virtual bool accept();
   virtual void execute( Int32 arg );
};

class Vehicle::OrderRetreat : public Vehicle::Order
{
  public:
   Int32   targetId;
   Int32   sourceId;                     // stored 0; execute latches the owner's tracked target's id here
   Point3F point;                        // the point to run to; execute fills it in
   Int32   lastGroupId;                  // not written by the arm; id of the group target last cycled
   Int32   memberIndex;                  // not written by the arm; group member index

   virtual bool accept();
   virtual void execute( Int32 arg );
};



// Queue an attack order on `owner`.  Inline at each site: the owner and the id are copied into
// registers of their own before the record is allocated.
inline void queueAttackOrder( Vehicle *owner, Int32 targetId )
{
   Vehicle::OrderAttack *o = new Vehicle::OrderAttack;
   o->kind     = 2;
   o->targetId = targetId;
   o->heading  = 0;
   owner->runGuardedCallback( o );
}

// Queue a retreat order with no target and no point on `owner`.
inline void queueRetreatOrder( Vehicle *owner )
{
   Vehicle::OrderRetreat *o = new Vehicle::OrderRetreat;
   o->kind     = 0x20;
   o->targetId = 0;
   o->sourceId = 0;
   o->point.set( 0.0f, 0.0f, 0.0f );
   owner->runGuardedCallback( o );
}

#endif
