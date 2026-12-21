#include <ssVehicleParts.h>
#include <ssTags.h>


// Typed views of the `void *` / `const void *` parameters (the entry points keep their signatures: public
// symbols).  The objects are read through these casts, not typed locals, which would change bcc32's
// register allocation.  One mutable and one const overload each.



// _ftol: Borland's __ftol truncates toward zero; the cast emits the same call.
static inline Int32 sFtol( long double v ) { return (Int32) v; }


// The position codec's limits.  The short form sends the low 14 bits of x and y; the wide form sends 22.  A change in the top two
// bits of the 14-bit window (PositionShortFormTopBits) forces the wide form.  z is sent as sign and magnitude, 16 bits wide
// unless the magnitude reaches PositionZShortPositiveLimit / PositionZShortNegativeLimit, then 32 behind an escape.
enum PositionCodec
{
   PositionShortFormTopBits     = 0x3000,
   PositionZShortPositiveLimit  = 0x10000,
   PositionZShortNegativeLimit  = 0x8000
};

enum { PositionZBias = 0x8000 };   // added to the encoded z so that heights below the terrain stay positive

// An ammo count below this fits the 7-bit field; the rest go out as 15 bits behind a flag.
enum { AmmoShortFormLimit = 0x80 };

// Herc::packAnimationStatus: the previous / current / next movement mode, 4 bits each.
enum { MovementModeTripleMask = 0xfff };

//@WRITTEN 0x00495440 SSPositionRecord::detectChange
void SSPositionRecord::detectChange( const Point3F &pos, bool *changed, bool *needFull )
{
   *needFull = false;
   Point3I p;
   p.x = (Int32) ( ( pos.x + 24576.0f ) * 64.0f );
   p.y = (Int32) ( ( pos.y + 24576.0f ) * 64.0f );
   p.z = (Int32) ( ( pos.z - terrainHeight( pos ) ) * 64.0f ) + PositionZBias;
   if( p == packedPosition )
      *changed = false;
   else
   {
      *changed = true;
      if( ( p.x & PositionShortFormTopBits ) != ( packedPosition.x & PositionShortFormTopBits ) )
         *needFull = true;
      else if( ( p.y & PositionShortFormTopBits ) != ( packedPosition.y & PositionShortFormTopBits ) )
         *needFull = true;
   }
   packedPosition = p;
}

// The writer of ssVehicleGhost.cpp's ssPosRecUnpack.
//@WRITTEN 0x00495548 SSPositionRecord::packPosition
void SSPositionRecord::packPosition( BitStream *bs, bool full ) const
{
   if( bs->writeFlag( full ) )
   {
      bs->writeInt( packedPosition.x, 22 );
      bs->writeInt( packedPosition.y, 22 );
   }
   else
   {
      bs->writeInt( packedPosition.x, 14 );
      bs->writeInt( packedPosition.y, 14 );
   }
   Int32 width;
   if( packedPosition.z >= PositionZShortPositiveLimit || -packedPosition.z >= PositionZShortNegativeLimit )
   {
      bs->writeInt( IDSTR_PEOPLE_BANNED, 17 );
      width = 32;
   }
   else
      width = 16;
   if( bs->writeFlag( packedPosition.z < 0 ) )
      bs->writeInt( -packedPosition.z, width );
   else
      bs->writeInt( packedPosition.z, width );
}
