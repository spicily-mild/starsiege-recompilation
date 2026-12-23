#include <ssGuiSummaryControls.h>
#include <simGame.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

namespace SimGui
{


//------------------------------------------------------------------------------------------------
// the text, and the preview bitmap stretched into the body -- or, with none, "NONE" / "AVAILABLE"
// in the highlight font.
//------------------------------------------------------------------------------------------------

//@WRITTEN 0x004e28a8 GuiPreviewWin::onPreRender
void GuiPreviewWin::onPreRender()
{
   setUpdate();
}

//@WRITTEN 0x004e28b0 GuiPreviewWin::onRender
void GuiPreviewWin::onRender( GFXSurface *sfc, Point2I offset, const Box2I & )
{
   if( !(bool)hFont )
      return;

   // The four corners: frame 0 across the top, frame 1 across the bottom, mirrored on the right.
   GFXBitmap *corner = hBitmapArray->getBitmap( 0 );
   sfc->drawBitmap2d( corner, &offset, GFX_FLIP_NONE );
   Point2I at( offset.x + extent.x - 1 - corner->width, offset.y );
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_X );
   corner = hBitmapArray->getBitmap( 1 );
   at.set( offset.x, offset.y + extent.y - 1 - corner->height );
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_NONE );
   at.x = offset.x + extent.x - 1 - corner->width;
   sfc->drawBitmap2d( corner, &at, GFX_FLIP_X );

   // The two side rules, between the corners.
   RectI r( offset.x,
            offset.y + hBitmapArray->getBitmap( 0 )->height,
            offset.x + 1,
            offset.y + extent.y - 2 - hBitmapArray->getBitmap( 1 )->height );
   sfc->drawRect2d_f( &r, 0xf4 );
   r.upperL.x = offset.x + extent.x - 3;
   r.lowerR.x = offset.x + extent.x - 2;
   sfc->drawRect2d_f( &r, 0xf4 );

   // The title bar between the top corners, and the text centred in it.
   Int32 cornerWidth = hBitmapArray->getBitmap( 0 )->width;
   r.upperL.set( offset.x + cornerWidth, offset.y );
   r.lowerR.set( offset.x + extent.x - cornerWidth - 2, offset.y + 15 );
   sfc->drawRect2d_f( &r, 0xf0 );
   Int32 width = hFont->getStrWidth( text );
   Point2I textAt( r.upperL.x + ( r.lowerR.x - r.upperL.x - width ) / 2,
                   r.upperL.y + ( r.lowerR.y - r.upperL.y - hFont->getHeight() ) / 2 + textVPosDelta );
   sfc->drawText_p( hFont, &textAt, text );

   // The bottom rule between the bottom corners.
   cornerWidth = hBitmapArray->getBitmap( 1 )->width;
   r.upperL.set( offset.x + cornerWidth, extent.y + offset.y - 3 );
   r.lowerR.set( offset.x + extent.x - cornerWidth - 2, extent.y + offset.y - 2 );
   sfc->drawRect2d_f( &r, 0xf4 );

   // The body: 5 in from the left, 2 below the top corner, 6 in from the right and bottom.
   Int32 below = hBitmapArray->getBitmap( 0 )->height + 2;
   RectI body;
   body.upperL.x = 5;
   body.upperL.y = below;
   body.lowerR = extent;
   body.lowerR.x -= body.upperL.x;
   body.lowerR.y -= body.upperL.y;
   body.lowerR.x -= 6;
   body.lowerR.y -= 6;
   body.upperL.x += offset.x;
   body.upperL.y += offset.y;
   if( (bool)hBitmap )
   {
      sfc->drawBitmap2d( hBitmap, &body.upperL, &body.lowerR, GFX_FLIP_NONE );
   }
   else if( (bool)hFontHL )
   {
      const char *str = SimTagDictionary::getString( manager, IDSTR_NONE );
      Point2I lineAt;
      lineAt.y = body.upperL.y + ( body.lowerR.y >> 1 ) - hFontHL->getHeight();
      if( str )
      {
         lineAt.x = body.upperL.x + ( ( body.lowerR.x - hFontHL->getStrWidth( str ) ) >> 1 );
         sfc->drawText_p( hFontHL, &lineAt, str );
      }
      str = SimTagDictionary::getString( manager, IDSTR_AVAILABLE );
      lineAt.y += hFontHL->getHeight();
      if( str )
      {
         lineAt.x = body.upperL.x + ( ( body.lowerR.x - hFontHL->getStrWidth( str ) ) >> 1 );
         sfc->drawText_p( hFontHL, &lineAt, str );
      }
   }
}

// Called from onAdd: GuiTitleWin's loader for this class's array, with the
// transparent attribute on its two bitmaps.  Neither the load nor the bitmaps are null-tested.
//@WRITTEN 0x004e2fe8 GuiPreviewWin::loadBitmapArray
void GuiPreviewWin::loadBitmapArray( Int32 tag )
{
   if( !manager )
      return;
   ResourceManager *rm = SimResource::get( manager );
   if( !rm )
      return;
   const char *fileName = SimTagDictionary::getString( manager, tag );
   hBitmapArray = rm->load( fileName, true );
   for( int i = 0; i < 2; i++ )
      hBitmapArray->getBitmap( i )->attribute |= BMA_TRANSPARENT;
}

//@WRITTEN 0x004e30a8 GuiPreviewWin::onAdd
bool GuiPreviewWin::onAdd()
{
   if( !SimpleText::onAdd() )
      return false;
   loadBitmapArray( IDPBA_PREVIEW_WIN );
   return true;
}

// Loads the preview by file name -- the name less its last extension, "<name>.pal" and
// "<name>.bmp" through the resource manager, then palette entries 10..99 of the picture copied
// (red, green, blue) into the focused world's palette and installed with no transition.  With no
// manager or name, or either load failing, both handles are released and the result is false.
// No caller in the image.
//@WRITTEN 0x004e30cc GuiPreviewWin::setBitmap
bool GuiPreviewWin::setBitmap( const char *name )
{
   setUpdate();
   if( !manager || !name )
   {
      hPalette = (ResourceObject *)NULL;
      hBitmap  = (ResourceObject *)NULL;
      return false;
   }

   char base[256];
   strcpy( base, name );
   for( int i = strlen( base ) - 1; i >= 0; i-- )
      if( base[ i ] == '.' )
      {
         base[ i ] = '\0';
         break;
      }

   ResourceManager *rm = SimResource::get( manager );
   if( rm )
   {
      char file[256];
      sprintf( file, "%s.pal", base );
      hPalette = rm->load( file, true );
      sprintf( file, "%s.bmp", base );
      hBitmap = rm->load( file, true );
   }

   if( !(bool)hPalette || !(bool)hBitmap )
   {
      hPalette = (ResourceObject *)NULL;
      hBitmap  = (ResourceObject *)NULL;
      return false;
   }

   Resource<GFXPalette> worldPal = SimGame::get()->getWorld()->getPalette();
   if( (bool)worldPal )
   {
      for( int c = 10; c <= 99; c++ )
      {
         worldPal->palette[ 0 ].color[ c ].peRed   = hPalette->palette[ 0 ].color[ c ].peRed;
         worldPal->palette[ 0 ].color[ c ].peGreen = hPalette->palette[ 0 ].color[ c ].peGreen;
         worldPal->palette[ 0 ].color[ c ].peBlue  = hPalette->palette[ 0 ].color[ c ].peBlue;
      }
      SimGame::get()->getWorld()->setPalette( worldPal, -1 );
   }
   return true;
}

//------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------

}  // namespace SimGui
