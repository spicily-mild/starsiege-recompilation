#ifndef _SSDAMAGESTATE_H_
#define _SSDAMAGESTATE_H_

// ml.h is the whole math tree in dependency order; m_mat3.h alone does not compile.
#include <FearDcl.h>
#include <ml.h>
#include <simShapeGroupRep.h>

// Original derived representative owning the StaticShape child bounds path. This class adds no data
// to SimShapeGroupRep; its recovered refreshBoundingBox method is called directly by the
// StaticShape damage-parent path. Persistent registration (tag SGRE, 0x108) is in the original module;
// see ssDamageState.cpp.
class ShapeGroupRep : public SimShapeGroupRep
{
   typedef SimShapeGroupRep Parent;

public:
   DECLARE_PERSISTENT( ShapeGroupRep );
   ShapeGroupRep();
   bool processQuery( SimQuery *q );
   bool onAdd();
   void _addObject( SimObject *o );
   void _removeObject( SimObject *o );
   Persistent::Base::Error read( StreamIO &s, int version, int user );
   Persistent::Base::Error write( StreamIO &s, int version, int user );
   void refreshBoundingBox();
   SimShape *findHighestPriorityChild();
};

//
// ssDamageState.h -- three functions off the destruction chain: setTrackedTarget (a target setter, not a
// damage updater), breakIntoPartDebris and markVehicleDestroyed.
// Their float pools (0.6f 0.8f 0.0f 1.0f; and 1.0f) appear below as
// named constants. Each routine is split into a pure decision over the values the original code reads
// and a record of the effects it asks for, which the caller performs.
//


//=================================================================================================
//  1. -- setTrackedTarget
//=================================================================================================
//
// Installs a new value in the vehicle's tracked target and runs the bookkeeping of a target changing; it
// does not touch
// the damage table.  `srv` is (SimGame::get()->getManager(1) == the vehicle's manager), recomputed seven
// times; `t` is
// the incoming target.
//
//   - a target with the hierarchy flag is replaced by its highest-priority child;
//   - a target being deleted is dropped, and an unchanged target returns at once;
//   - clearing a target resets the aim record; on the server, a locally owned vehicle with no target re-aims its
//     turret axes;
//   - the outgoing target is released: its object id is latched for some flag combinations, and unless it is being
//     deleted it gets clearNotify, clearTaskOnTargetDeleted and, on the server, a 0x452 event;
//   - the new target is queried (type 0x494); a refusal clears it, otherwise a 0x451 event, deleteNotify and, on the
//     server, a 0x452 event are sent; on a client the target-acquired / lost sound (hostile or not) plays and the
//     target's display tag is stored;
//   - a client records the target change packet; a server with a latched target posts a 0x401 event with
//   sub-code 0x17.
// The hostility test is `own && qm && g_ssTeamHostility[ bitMaskToIndex(own) ] & qm`: an
// unaffiliated participant is never hostile here, while resolveCurrentTargetId (ssScoring.h) treats
// one as always hostile, and it indexes by the target's team where this indexes by its own. The
// 0x494 query is a zeroed 0x18-byte record the target fills in; it is
// modelled as an input.

// ShapeGroupRep::findHighestPriorityChild, no callees. Walks owner's child array for
// the owner's entries, skipping any child whose state byte has bit 1 set, and returns the one
// with the greatest Int32. Ties keep the first; the seed is -1 and every compare is
// signed, so an all-negative walk returns 0.


//=================================================================================================
//  2. -- breakIntoPartDebris
//=================================================================================================
//
// If the vehicle is already destroyed, return.  Otherwise: build the parts vector, find the resource manager,
// markVehicleDestroyed( this, 1 ), load the game actions when locally owned, reset the shape's material list, update
// each detail's node transforms and breakShape the first detail into the parts.  The chooser's probability is
// patched (0.8f - 0.6f * a global).  With at least one part, only the first is used: its transform is multiplied into
// the world transform, a SimPartDebris( part, 1000.0f ) is made with that transform and the parent's velocity, the
// part's transform is reset to identity, the explosion is set (id, 600.0f) and the debris is added to the manager.
//
// One debris object is made, not one per piece. The chooser array holds two SimDebrisPartInfo
// records { 0x0005dfec, 150.0f, 5.0f, 0.1f, 0.5f, ... } and { 0x0005dfe9, ... p = 1.0f ... };
// the patched field is `p`, the probability that a part fitting the entry uses its id, and the
// list is static because the debris holds onto it. The inlined identity() stores in this tree's
// order (the elements, then `and ~5`, three zeros, `and ~2`); the global the probability reads has an
// image value of 1.0f (p = 0.2f); object 0x275 (629) is not identified.


//=================================================================================================
//  3. -- markVehicleDestroyed
//=================================================================================================
//
// Its first store, `destructionState = arg`, is the destroyed mark that breakIntoPartDebris and the
// part-destruction walk open with; the events are the announcement.  The four callers are explode,
// breakIntoPartDebris, pullOff and notifyPlayerRemoved.  `srv` as above; `g` is a global byte.
//
// It stores the destroyed mark, assigns the object flags (bit 14 set, bit 9 clear: an assignment, not an OR), clears
// the tracked-fire timer and a byte of the AI record.  On the server with the game flag, a vehicle without an owning
// client that is not locally owned also clears a byte of the campaign roster.  On the server the player's squad
// vehicle posts a 0x401 event (sub-code 0x0c, time + 1.0f) to the PlayerManager; on a client a ChannelEvent (sound
// 0x0006f158) is posted.
//
// The manager's time is the current time in seconds. The 0x401 event is the class initSpawnedVehicle
// posts (sub-code 0x06 there, 0x17 in setTrackedTarget); the event address is
// { object, objectId, managerId }, 0x273 = PlayerManager, 0x287 = 647 not identified. An owning client of -1
// is read as "no owning client". The assignment to the flags is not an OR: resolveCurrentTargetId reads
// the result.

#define SS_DESTROYED_VEHICLE_TYPE   0x4000L       // whole type assignment
#define SS_DESTROY_MESSAGE_CODE     0x0c
#define SS_DESTROY_MESSAGE_DELAY    1.0f
#define SS_DESTROY_SQUAD_NAME       "PlayerSquad\\Player"


//=================================================================================================
//  4.  Where breakIntoPartDebris is called
//=================================================================================================
//
// Its one caller is unpackUpdate: the else of a readFlag, so the two arms
// under that stream bit, explode and shed parts, both need a record that is not a create.
// locallyControlled is Vehicle::isLocallyOwned(); alreadyDestroyed is
// Vehicle::destructionState, the Herc reader's last wire operation, through
// ssAlreadyDestroyed(); detailScale is the original global, which this tree does not
// hold (ssExplode.h carries it in its context). The original body is Vehicle::breakIntoPartDebris
// (game/code/ssDamageState.cpp), which the ghost reader's break arm calls.

#endif
