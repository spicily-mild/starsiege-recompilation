#ifndef _SSTRIGGERCOMMAND_H_
#define _SSTRIGGERCOMMAND_H_
#include <simBase.h>
class Vehicle;
class SimActionEvent;

// Targeteur, the element of the vehicle's touch list, is defined with the vehicle class.
#include <ssVehicleClass.h>
#include <ssTags.h>
#include <ssHercEvents.h>

// RTTI identities and layouts recovered from the original target-change producer
// and scan producer: TargeteurChangedEvent is 0x28 bytes and ScanEvent is 0x24 bytes.
// The 0x451 attach notification has its own RTTI class below, despite sharing the entering byte.
class TargeteurChangedEvent : public SimEvent
{
public:
   UInt8             entering;   // non-zero = entering target, zero = leaving target
   Vehicle *vehicle;
   TargeteurChangedEvent() {}
   TargeteurChangedEvent( Vehicle *in_vehicle, UInt8 in_entering )
   {
      type     = 0x452;
      entering = in_entering;
      vehicle  = in_vehicle;
   }
};

// The distinct RTTI class used by Vehicle::setTrackedTarget's 0x451 attach notification.
// The original producer writes the action but leaves the device word untouched; vehicle dispatch reads only
// the byte. Keep this type separate from the 0x452 TargeteurChangedEvent despite shared offsets.
class DamageChangedEvent : public SimEvent
{
public:
   UInt8      entering;
};

// The source event at type 0x469, produced by vehicle-state unpack and dispatched by a target.
class ScanEvent : public SimEvent
{
public:
   SimObject        *source;
   ScanEvent() { type = SS_EV_RUN_TRIGGER; }   // the inline constructor stores the type inside the allocation's non-null arm; the source is stored after the arms merge

   // The original producer (Vehicle::unpackVehicleState): manager, source and target
   // reach it as by-value parameters, which is why the original keeps all three in frame slots.
   static void post( SimManager *manager, SimObject *from, SimObject *target )
   {
      ScanEvent *event = new ScanEvent;
      event->source = from;
      event->address.set( target->getId() );
      manager->postCurrentEvent( event );
   }
};

// The 0x452 payload is the trigger-volume event used by the Vehicle handler.
typedef TargeteurChangedEvent SSTriggerVolumeEvent;
typedef ScanEvent SSTriggerSourceEvent;

//
// ssTriggerCommand.h -- the trigger and in-game-command cluster, recovered from Starsiege.exe.
//
//   HandleInGameCommand        3529 B   Vehicle event 0x40b, and the default arm of
//                                                   handleVehicleControlAxisEvent
//   CheckTriggerVolumes         549 B   Vehicle event 0x452
//   PopObjectActionMap           84 B   Vehicle event 0x402
//   RunTriggerForEventSource     75 B   Vehicle event 0x469
//   Vehicle event 0x451
//
// handleInGameCommand is the in-match player command dispatcher: it switches on the event's action
// (SimActionEvent::action), with a jump table based at 500002 and a compare tree to 500222 over
// the IDACTION_* ids of action.strings.cs (IDACTION_BEG 500000 .. IDACTION_END 500999). It is the
// default arm of handleVehicleControlAxisEvent (a call into the trigger handler), which
// keeps the axis ids and forwards everything else here, and Vehicle::processEvent case 0x40b
// calls it. Its subsystem arms touch ecm, thermalDiffuser, shield,
// sensors, capacitor, shieldCapacitor, turbineBoost and
// computer.
//
// The five command-menu arms (GENERAL_COMMAND 500110, ORDER_SQUADMATE_1/2/3/ALL 500111..500114,
// about 850 bytes) open with a test of `(Int32)(Int8) gSaveGameLoaded
// < 1` (prologue), so in multiplayer they return immediately.
//
// Jump tables: one has 38 entries (index = action - 500002; 15 are the default arm
// of the table) and the other has 5 entries, the SCAN_TARGET outcome selector.
//
// The vehicle fields it reads or writes are typed members of Vehicle; the offsets are in their
// declarations.

// The five subsystem records the dispatcher gates, with the "installed and undamaged" test spelled
// at a displacement per record:
//
//    capacitor        record's component and entry set, entry not queued
//    shieldCapacitor  record's component and entry set, entry not queued
//    turbineBoost     record's definition and entry set, entry not queued
//    ecm              record's component and entry set, entry not queued
//    thermalDiffuser  record's component and entry set, entry not queued
//
// The destroyed byte of the pointed-at record is Damage::Component::queued, the destroyed flag.
// is the out-of-line copy of the first spelling.

// The five handlers, spelled as ssHercEvents.cpp declares them.

// Vehicle event 0x40b and handleVehicleControlAxisEvent's default arm.
// Returns false for an unhandled action id and true for every handled one.

// Vehicle event 0x452 -- a trigger volume was entered or left.  Always returns true.

// Vehicle event 0x469 -- run the object's trigger script for the event's source.
// Always returns true.

// Vehicle event 0x451. It copies the event's byte (raw, not normalised to
// 0/1) into a Vehicle latch and returns true: the writer of the latch Vehicle::processQuery 0x496
// reads and clears.

// Vehicle event 0x402.  One parameter.

// is gSaveGameLoaded (defined in esBasePlugin.cpp), the single-player / save-game flag.

// Five bytes the command-menu arms write, just after gSSOrderMenuIndex
// and gSSOrderMenuDirty of inc/ssOrderList.h: one order-menu state block.
//
//    GENERAL_COMMAND      7d=1  7e=1  7f=0  80=0  81=0
//    ORDER_SQUADMATE_1    7d=0  7e=1  7f=1
//    ORDER_SQUADMATE_2    7d=0  7e=1              80=1
//    ORDER_SQUADMATE_3    7d=0  7e=1                    81=1
//    ORDER_ALL_SQUADMATES 7d=0  7e=1  7f=1  80=1  81=1
//
// The three single-squadmate arms do not clear the other two bytes (as in the original), so selecting
// squadmate 2 after squadmate 1 leaves both set.
extern unsigned char gSSOrderMenuGeneral;
extern unsigned char gSSOrderMenuActive;
extern unsigned char gSSOrderMenuSquad[ 3 ];

#endif
