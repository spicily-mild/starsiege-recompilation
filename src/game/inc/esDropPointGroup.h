//
// esDropPointGroup.h -- ESDropPointGroup, recovered from Starsiege.exe.
//
// The second of the four persistent classes a original .mis needs.  Recovered facts:
//
//    persistent tag   ESDP (0x50445345), class id 0 (no id, unlike ESNavMarker's 0x106)
//    original size     0x70, from `push 0x70; call operator_new` in the factory
//    base             SimGroup
//    object
//    TaggedClass, its
//
// It is the simplest of the four by a wide margin: the constructor sets ONE field and the stream
// methods add nothing at all.
//
// NO read/write overrides here, deliberately.  The original class does override both, but both are
// pure delegation -- slot 0 is `call SimGroup::read; ret` and slot 1 is
// `call SimGroup::write; ret`, with no stream traffic of their own.  This tree's SimGroup declares
// both virtual (Sim/inc/simBase.h:420), so inheriting them produces the same bytes on the wire and
// the same dispatch.  Writing two forwarding overrides would look more faithful while being exactly
// equivalent.
//
// What that means for the format: an ESDP record IS a SimGroup record.  The tag is the only thing
// distinguishing it, which is presumably the point -- it marks a group as the drop points.
//
#ifndef _ESDROPPOINTGROUP_H_
#define _ESDROPPOINTGROUP_H_

#include <simBase.h>
#include <m_mat3.h>
#include <m_box.h>

class SimManager;
class SimSet;

class ESDropPointGroup : public SimGroup
{
   protected:
      typedef SimGroup Parent;

   public:
      DECLARE_PERSISTENT(ESDropPointGroup);

      // The only field the original constructor sets, and it sets it to 0.  Never read from
      // or written to the stream.
      //
      // Its purpose is now established and the name is kept only because it is already in use:
      // it is the round-ROBIN cursor of the drop-point selector.  chooseUnoccupiedDropPoint
      // reads it, starts its scan there, and writes (cursor + 1) % size
      // back.  Persisting it on the group rather than on the picker is what makes
      // successive spawns walk the drop points in order instead of all landing on the first.
      Int32 dropPointCursor;

      Persistent::Base::Error read( StreamIO &sio, int version, int user );
      Persistent::Base::Error write( StreamIO &sio, int version, int user );

      ESDropPointGroup() { dropPointCursor = 0; }   // inline: the factory holds the only copy
};


//---------------------------------------------------------------------------------------------
// THE DROP-point selection rule, from chooseDropPointTransform and
// chooseUnoccupiedDropPoint.  See esDropPointGroup.cpp for the read.
//---------------------------------------------------------------------------------------------

// And, identically.  Moves *z when the terrain


// The mask, handed to the container query as SimContainerQuery::mask.
#define SSDropPointOccupancyMask 0x1c200

// The two ends of the occupancy ray, and the terrain-snap epsilon, as read from
#define SSDropPointBoxAbove   200.0f
#define SSDropPointBoxBelow   100.0f
#define SSDropPointSnapEps      0.01f

// chooseUnoccupiedDropPoint, __fastcall( vehicle, set, manager in registers ).
// Picks an unoccupied drop point of `set`, delivers its transform to the vehicle and returns true;
// returns false only when `set` is empty.
class Vehicle;

#endif
