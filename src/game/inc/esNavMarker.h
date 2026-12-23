//
// esNavMarker.h -- ESNavMarker, a Starsiege addition (it exists in the original image only).
//
//    persistent tag   ESNM (0x4d4e5345), class id 0x106
//    original size     0x22c, from `push 0x22c; call operator_new` in the factory
//    constructor, destructor
//    base             SimMarker; SimMarker answers the 0x401 position query
//
// Only colorIndex (run through teamMaskToColorIndex) and nameTag / nameString (resolved through the
// string table) are named from evidence; the other fields keep their offsets. The original class
// has gaps this declaration does not reproduce (0x1a0..0x1ef and 0x1f9..0x223 are untouched by the
// constructor and unread by the stream). The Vehicle holds an ESNavMarker (placeNavMarker,
// allocates it).
#ifndef _ESNAVMARKER_H_
#define _ESNAVMARKER_H_

#include <ssEventTypes.h>
#include <simMarker.h>
#include <simBase.h>
#include <ssTags.h>

class SimTerrain;
class SimSet;
class BitStream;
namespace Net { class PacketStream; }

class ESNavMarker : public SimMarker
{
   protected:
      typedef SimMarker Parent;

   public:
      DECLARE_PERSISTENT(ESNavMarker);

      // Constructor values are the original ones, in the original order.
      UInt8       colorIndex;      // 0xf0
      // The raw team mask, 0x0f; colorIndex is the same byte run through
      // teamMaskToColorIndex (buildDisplayName, sets both from vehicle->[0x428]).
      UInt8       teamMask;
      // The marker's id, -1.  markerIndexForId compares its argument against
      // the entry's id, and the marker set is kept sorted ascending on this field.
      Int32       markerId;
      // The name buffer: unpackUpdate reads a Huffman string straight into it (
      // BitStream::readString) and then stores its address into the name pointer. Sized 0x54, the gap to the pointer,
      // which is a floor (readString's parameter is char[256] and the encoded length is 8 bits); no
      // original marker name comes close to 83 characters. The constructor zeroes the first byte.
      char        nameBuf[ 84 ];
      const char *nameString;      // from nameTag on the file path, nameBuf on the wire
      Int32       nameTag;
      // The ground-alignment flag, 1.  The ground alignment below is out of date: set by the constructor, by a transform event (processEvent) and by
      // inspectRead; onSimRenderQueryImage recomputes the alignment from the terrain under the marker and clears it.
      UInt8       groundAlignmentStale;
      // The rotation that stands the marker on the ground (its up axis is the surface normal found under it);
      // onSimRenderQueryImage spins it about z by the world time and stores the product as the marker's own rotation.
      // The constructor leaves it alone.
      RMat3F      groundAlignment;
      // A flag, 1.
      bool        displayable;
      // The last world time advanceAnimation / onSimRenderQueryImage stamped, 0.0f; a float
      // (advanceAnimation subtracts it from a world time).
      float       lastAnimationTime;

      ESNavMarker();
      ~ESNavMarker();
      Int32 getMarkerId() const { return markerId; }

      // Overrides of the original vtable, by slot: 0 read, 1 write, 5 getClass, 7 destructor, 8 processEvent,
      // 11 inspectRead, 12 inspectWrite, 13 onAdd, 14 onRemove, 25 packUpdate,
      // 26 unpackUpdate, 45 getDefaultShape, 48 onSimRenderQueryImage, 50 onSimEditEvent,
      // 52 shapeOn.  Every other slot is SimMarker's.
      bool  processEvent( const SimEvent *event );
      void  inspectRead( Inspect *inspect );
      void  inspectWrite( Inspect *inspect );
      bool  onAdd();
      void  onRemove();
      UInt8 markerIsOthersPersonal( UInt8 team, SimManager *manager );

   protected:
      // The nav point's own model, xNavPoint.dts (tag 0x55d16), in place of
      // SimMarker's pyramid.  SimMarker::shapeOn loads whatever this names.
      virtual Int32 getDefaultShape() { return IDDTS_NAVMARKER; }
      virtual bool  onSimRenderQueryImage( SimRenderQueryImage *query );         // slot 48
      virtual bool  onSimEditEvent( const SimEditEvent *event );                 // slot 50
      virtual void  shapeOn();       // SimMarker's, then the translucent bitmap and the reversed thread

   public:

      Error read( StreamIO &, int version, int );
      Error write( StreamIO &, int version, int );
      void  unpackUpdate( Net::GhostManager *, BitStream * );
      DWORD packUpdate( Net::GhostManager *, DWORD mask, BitStream * );

      // The three setters are the same 15 bytes: one byte store, then setMaskBits(0xFFFFFFFF), which
      // marks all 32 bits so the next packUpdate resends the whole record. They differ in the offset
      // stored to (0x194, 0x195, 0x224).
      void setColorIndex( UInt8 index );
      void setTeamMask( UInt8 mask );
      void setDisplayable( bool on );
      void setName( const char *name );

      void advanceAnimation( bool forward );
};


// The 0x46b event (NavMarkerEventType, 1131), built and posted by postNavMarkerEvent.
// Its observable effect is "client, this marker is your order target". RTTI name ESNavMarkerEvent
// (descriptor, sizeof 0x28, base SimEvent).
//
// The wire (no SimEvent addressing): a flag + 10-bit ghost index of the marker (the flag is
// "index != -1"), then the event's flag. unpack resolves the ghost back and dynamic_casts it to
// ESNavMarker; when the PlayerPacketStreamClient (object 0x27c) holds a control
// object the event is addressed to that object's id, otherwise the marker's id goes into the
// mailbox (ssOrderMarkerMailbox) that initSpawnedVehicle drains.
class ESNavMarkerEvent : public SimEvent
{
   public:
      bool         flag;     // -- written twice by the builder; see the .cpp
      ESNavMarker *marker;   // -- a raw pointer, replaced by a ghost index on the wire

      // Inline, as in the original: the body expands inside the poster. address, flags,
      // time, sourceManagerId and marker are not written; the builder
      // overwrites flag a few instructions later (esPostNavMarkerOrderEvent in esNavMarker.cpp).
      ESNavMarkerEvent()
      {
         type   = NavMarkerEventType;   // 0x46b
         flag   = 1;
      }

      DECLARE_PERSISTENT( ESNavMarkerEvent );
      virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
      virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// the one-slot order-marker mailbox (esNavMarker.cpp); ESNavMarkerEvent::unpack is its original writer.
extern Int32 ssOrderMarkerMailbox;


// The free functions take the objects the original code resolves through the manager's vtable.

// Id -> index over the marker set, or -1.
Int32 esMarkerIndexForId( Int32 markerId, SimSet *markerSet );

// Takes an id and calls esMarkerIndexForId to get the index. Returns 0 for
// "hidden" as well as for "not found".
ESNavMarker *esFindVisibleMarkerById( Int32 markerId, SimManager *manager );

// True when the marker is another player's personal marker in a team at war with itself, and both marker walks then SKIP it
// (ssTriggerCommand.cpp has the derivation). ESNavMarker::markerIsOthersPersonal.

void esPostNavMarkerOrderEvent( SimManager *manager, ESNavMarker *marker,
                                const Int32 *clientIdCell, bool flag );

class Vehicle;

// The marker the vehicle's order-target id (orderTargetMarkerId) names, if it is displayable.

// The current order target (orderTargetMarkerId) is stepped back, then orderTargetMarkerId becomes the id of the
// displayable marker `newMarkerId` names, or -1.
void esRefreshOrderTarget( Vehicle *vehicle, Int32 newMarkerId );

// Vehicle::buildMatchingObjectList, is declared in esNavMarkerInline.h: its return type names Vector<Sensor::Blip>.

// Returns nothing (the original routine ends `ret 0x8`).
void esPlaceNavMarker( Vehicle *vehicle, bool attachToSet, bool useGivenZ, Point2F at );

#endif
