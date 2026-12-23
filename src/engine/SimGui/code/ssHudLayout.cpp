#include <ssHudLayout.h>
#include <filstrm.h>

namespace Hud
{

IMPLEMENT_PERSISTENT_TAG( HudLayout, FOURCC( 'E', 'S', 'h', 'l' ) );

namespace
{
HudLayout *defaultLayoutObject = 0;
}

//@WRITTEN 0x0050ae04 Hud::HudLayout::HudLayout
HudLayout::HudLayout()
{
   for( Int32 i = 0; i < LayoutElementCount; i++ )
   {
      elements[ i ].enabled = 1;
      elements[ i ].fraction.x = 0.0f;
      elements[ i ].fraction.y = 0.0f;
      elements[ i ].settings[ 0 ] = 0;
      elements[ i ].settings[ 3 ] = 0;
      elements[ i ].settings[ 4 ] = 0;
      elements[ i ].settings[ 1 ] = 0;
      elements[ i ].settings[ 2 ] = 0;
   }
}

//@WRITTEN 0x0050ae68 Hud::getOrCreateHudLayoutDefaults
HudLayout *getOrCreateHudLayoutDefaults( SimManager *manager )
{
   if( !defaultLayoutObject )
   {
      defaultLayoutObject = new HudLayout;
      manager->addObject( defaultLayoutObject );
      defaultLayoutObject->elements[ 0 ].fraction.set( 0.5f, 0.5f );
      defaultLayoutObject->elements[ 5 ].fraction.set( 0.1f, 0.95f );
      defaultLayoutObject->elements[ 2 ].fraction.set( 0.5f, 0.5f );
      defaultLayoutObject->elements[ 3 ].fraction.set( 0.05f, 0.35f );
      defaultLayoutObject->elements[ 4 ].fraction.set( 0.5f, 0.5f );
      defaultLayoutObject->elements[ 1 ].fraction.set( 0.9f, 0.95f );
      defaultLayoutObject->elements[ 1 ].settings[ 0 ] = 2;
      defaultLayoutObject->elements[ 6 ].fraction.set( 0.04f, 0.02f );
      defaultLayoutObject->elements[ 6 ].settings[ 0 ] = 3;
      defaultLayoutObject->elements[ 7 ].fraction.set( 0.96f, 0.02f );
      defaultLayoutObject->elements[ 7 ].settings[ 0 ] = 6;
      defaultLayoutObject->paletteIndex = 0;
      defaultLayoutObject->elements[ 8 ].fraction.set( 0.5f, 0.5f );
      defaultLayoutObject->elements[ 9 ].fraction.set( 0.5f, 0.0f );
      defaultLayoutObject->elements[ 9 ].settings[ 0 ] = 2;
      defaultLayoutObject->elements[ 10 ].fraction.set( 0.5f, 0.5f );
      defaultLayoutObject->elements[ 11 ].fraction.set( 0.5f, 0.8f );
      defaultLayoutObject->elements[ 12 ].fraction.set( 0.95f, 0.3f );
      defaultLayoutObject->elements[ 13 ].fraction.set( 0.4f, 0.26f );
      defaultLayoutObject->elements[ 14 ].fraction.set( 0.5f, 0.26f );
      defaultLayoutObject->elements[ 15 ].fraction.set( 0.6f, 0.26f );
      defaultLayoutObject->elements[ 16 ].fraction.set( 0.41f, 0.65f );
      defaultLayoutObject->elements[ 17 ].fraction.set( 0.5f, 0.5f );
   }
   return defaultLayoutObject;
}

//@WRITTEN 0x0050b078 Hud::HudLayout::write
Persistent::Base::Error HudLayout::write( StreamIO &sio, int, int )
{
   sio.write( SS_HUD_LAYOUT_STREAM_FORMAT );
   sio.write( LayoutElementCount );
   for( Int32 i = 0; i < LayoutElementCount; i++ )
   {
      sio.write( elements[ i ].enabled );
      sio.write( elements[ i ].fraction.x );
      sio.write( elements[ i ].fraction.y );
      sio.write( sizeof( elements[ i ].settings ), &elements[ i ].settings );
   }
   sio.write( paletteIndex );
   return Persistent::Base::Ok;
}

//@WRITTEN 0x0050b14c Hud::HudLayout::read
Persistent::Base::Error HudLayout::read( StreamIO &sio, int, int )
{
   Int32 count;
   Int32 format;
   sio.read( &format );
   if( format > SS_HUD_LAYOUT_STREAM_FORMAT )
      return Persistent::Base::Ok;

   sio.read( &count );
   for( Int32 i = 0; i < count; i++ )
   {
      if( i < LayoutElementCount )
      {
         sio.read( &elements[ i ].enabled );
         sio.read( &elements[ i ].fraction.x );
         sio.read( &elements[ i ].fraction.y );
         sio.read( sizeof( elements[ i ].settings ), &elements[ i ].settings );
      }
   }
   sio.read( &paletteIndex );
   return Persistent::Base::Ok;
}

}  // namespace Hud
