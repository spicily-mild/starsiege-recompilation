//
// ssAreaDetach.cpp -- the area-damage applier and the part-detach event arms.
//
// Herc::processEvent and Vehicle::processEvent declare these functions as externs; the
// signatures here match those declarations.
//

#include <ssAreaDetach.h>

extern Random ssAreaRandom;



#define SS_AREA_RAND_A_SPAN  0.100000024f
#define SS_AREA_RAND_B_SPAN  0.3f
#define SS_AREA_RAND_D_SPAN  0.5f
#define SS_AREA_RAND_C_SPAN  0.05f




IMPLEMENT_PERSISTENT_TAG( ESDestroyEvent, ESDestroyEventType );

// The inline clamp pack applies to each quantised component: 511 and above gives 511, otherwise a value above -511
// stays and the rest gives -511.
static inline Int32 clampQuantised( Int32 value, Int32 limit )
{
   if( limit <= value )
      return limit;
   if( -limit >= value )
      return -limit;
   return value;
}

static inline Int32 clampQuantisedLast( Int32 value, Int32 limit )
{
   if( value >= limit )
      return limit;
   if( -limit >= value )
      return -limit;
   return value;
}

// SimEvent::unpack, the part from 7 bits, then six 10-bit signed ints: the offset times 0.1
// and the direction times 10.
//@WRITTEN 0x00484a1c ESDestroyEvent::unpack
void ESDestroyEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends this (to a ghost, ssVehicleModule.cpp); one from a client
   // would run Vehicle::pullOffPart on any server vehicle it names.  Refused as SimMessageEvent is.
   if( !verifyNotServer( manager ) )
      return;
#line 49
   SimEvent::unpack( manager, ps, bstream );
   part = bstream->readInt( 7 );
   offset.x = bstream->readSignedInt( 10 ) * 0.1f;
   offset.y = bstream->readSignedInt( 10 ) * 0.1f;
   offset.z = bstream->readSignedInt( 10 ) * 0.1f;
   direction.x = bstream->readSignedInt( 10 ) * 10.0f;
   direction.y = bstream->readSignedInt( 10 ) * 10.0f;
   direction.z = bstream->readSignedInt( 10 ) * 10.0f;
}

// SimEvent::pack, the part in 7 bits, then the six components as 10-bit signed ints: the offset
// times 10 and the direction times 0.1, each converted to an int first and clamped to
// +-511.  See the opposite scales unpack uses.
//@WRITTEN 0x00484af8 ESDestroyEvent::pack
void ESDestroyEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->writeInt( part, 7 );

   Int32 limit = 0x1ff;
   Int32 ox = (Int32) ( offset.x * 10.0f );
   Int32 oy = (Int32) ( offset.y * 10.0f );
   Int32 oz = (Int32) ( offset.z * 10.0f );
   ox = clampQuantised( ox, limit );
   oy = clampQuantised( oy, limit );
   oz = clampQuantised( oz, limit );
   bstream->writeSignedInt( ox, 10 );
   bstream->writeSignedInt( oy, 10 );
   bstream->writeSignedInt( oz, 10 );

   Int32 dx = (Int32) ( direction.x * 0.1f );
   Int32 dy = (Int32) ( direction.y * 0.1f );
   Int32 dz = (Int32) ( direction.z * 0.1f );
   dx = clampQuantised( dx, limit );
   dy = clampQuantised( dy, limit );
   dz = clampQuantisedLast( dz, limit );
   bstream->writeSignedInt( dx, 10 );
   bstream->writeSignedInt( dy, 10 );
   bstream->writeSignedInt( dz, 10 );
}

IMPLEMENT_PERSISTENT_TAG( ESRegenEvent,   ESRegenEventType );

// SimEvent::unpack, then the part from 7 bits.
//@WRITTEN 0x00484ccc ESRegenEvent::unpack
void ESRegenEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends this (to a ghost, ssVehicleModule.cpp); one from a client
   // would run Vehicle::detachAllPartsOf on any server vehicle it names.  Refused as SimMessageEvent is.
   if( !verifyNotServer( manager ) )
      return;
#line 96
   SimEvent::unpack( manager, ps, bstream );
   part = bstream->readInt( 7 );
}

// SimEvent::pack, then the part in 7 bits.
//@WRITTEN 0x00484cfc ESRegenEvent::pack
void ESRegenEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->writeInt( part, 7 );
}
