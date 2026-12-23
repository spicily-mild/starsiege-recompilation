#include <herc.h>
#include <simTerrain.h>

// The position's fixed point: 1/64 m a step, from an origin 24576 m below zero.
#define SS_PACKED_POSITION_STEP   0.015625f
#define SS_PACKED_POSITION_ORIGIN 24576.0f

// Original component-loss caller role; the sample's content name is unknown.
#define SS_GHOST_COMPONENT_LOSS_SOUND_ID 0x000706f4UL
// Original shield-loss caller role; the sample's content name is unknown.
#define SS_GHOST_SHIELD_LOSS_SOUND_ID 0x000706ebUL

//---------------------------------------------------------------------------------------------
// The nested readers.
//
// Each is called from Vehicle::unpackUpdate and each consumes bits, which is why they are here
// rather than inlined: SimPlanet's streamRead set exactly this trap once already -- a caller's
// listing shows a `call` and says nothing about the bits behind it.
//---------------------------------------------------------------------------------------------



// The ghost's position is applied, not only consumed: the quantised position is kept in the record, and
// the vehicle posts a transform event to itself on create and snaps on an update far from its last
// position. (Without this the client ghost sat at the origin in no container, and its sensor sweep
// found nothing.) The record holds the raw packed x/y/z, the decoded floats, and the terrain.
// The same stateful position decoder serves Tank and Herc.  The short form's two 14-bit values are
// the low bits of the packed coordinate; when their top two bits disagree with the stored value, the
// stored high part is stepped up or down to follow the wrap. Each is a Point2I local (x, then y).
//@WRITTEN 0x00495600 SSPositionRecord::unpack
void SSPositionRecord::unpack( BitStream *stream )
{
   if( stream->readFlag() ) {
      packedPosition.x = stream->readInt( 22 );
      position.x = packedPosition.x * SS_PACKED_POSITION_STEP - SS_PACKED_POSITION_ORIGIN;
      packedPosition.y = stream->readInt( 22 );
      position.y = packedPosition.y * SS_PACKED_POSITION_STEP - SS_PACKED_POSITION_ORIGIN;
   } else {
      Point2I value;

      value.x = stream->readInt( 14 );
      if( ( value.x & 0x3000 ) != ( packedPosition.x & 0x3000 ) ) {
         Int32 high = packedPosition.x >> 12;
         if( ( value.x & 0xfff ) < ( packedPosition.x & 0xfff ) )
            ++high;
         else
            --high;
         packedPosition.x = high << 12;
      }
      packedPosition.x = ( packedPosition.x & 0xffffc000 ) | value.x;
      position.x = packedPosition.x * SS_PACKED_POSITION_STEP - SS_PACKED_POSITION_ORIGIN;

      value.y = stream->readInt( 14 );
      if( ( value.y & 0x3000 ) != ( packedPosition.y & 0x3000 ) ) {
         Int32 high = packedPosition.y >> 12;
         if( ( value.y & 0xfff ) < ( packedPosition.y & 0xfff ) )
            ++high;
         else
            --high;
         packedPosition.y = high << 12;
      }
      packedPosition.y = ( packedPosition.y & 0xffffc000 ) | value.y;
      position.y = packedPosition.y * SS_PACKED_POSITION_STEP - SS_PACKED_POSITION_ORIGIN;
   }
   if( stream->readFlag() )
      packedPosition.z = -stream->readInt( 16 );
   else
      packedPosition.z = stream->readInt( 16 );
   if( packedPosition.z == (Int32) 0xffff0001 ) {
      if( stream->readFlag() )
         packedPosition.z = -stream->readInt( 32 );
      else
         packedPosition.z = stream->readInt( 32 );
   }
   position.z = terrainHeight( position ) + ( packedPosition.z - 0x8000 ) * SS_PACKED_POSITION_STEP;
}

// Clears the seven-dword position record. The roles of the seven dwords are not recovered: a constructor
// that zeroes all of them carries no type information, but one name for the record is better than a
// private layout per packer (seven call sites, in the Vehicle, Tank and Herc position packers). The
// compiler's order of the stores is a scheduling artefact, not a signal about the layout.
//@WRITTEN 0x00495868 SSPositionRecord::SSPositionRecord
SSPositionRecord::SSPositionRecord()
{
   terrain = 0;
   packedPosition.set( 0, 0, 0 );
   position.set( 0, 0, 0 );
}

// The height of the terrain at a point: the surface's z when there is a terrain and the point is on it,
// otherwise 0.0f.
//@WRITTEN 0x00495890 SSPositionRecord::terrainHeight
float SSPositionRecord::terrainHeight( const Point2F &at ) const
{
   if( terrain ) {
      CollisionSurface surface;
      if( terrain->getSurfaceInfo( Point2F( at.x, at.y ), &surface ) )
         return surface.position.z;
   }
   return 0.0f;
}


