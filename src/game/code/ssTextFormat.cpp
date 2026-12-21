#include <ssGuiSummaryControls.h>
#include <ssPlayerRep.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

namespace SimGui
{

//@WRITTEN 0x005021f8 SimGui::GuiTextFormat::onRender
void GuiTextFormat::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   if( mbOpaque )
   {
      RectI bounds( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y );
      surface->drawRect2d_f( &bounds, fillColor );
   }

   if( mbBoarder )
   {
      RectI bounds( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y );
      surface->drawRect2d( &bounds, boarderColor );
      bounds.upperL.x++;
      bounds.upperL.y++;
      bounds.lowerR.x--;
      bounds.lowerR.y--;
      surface->drawRect2d( &bounds, boarderColor );
   }

   Parent::onRender( surface, offset, updateRect );
}

//@WRITTEN 0x005022d8 SimGui::GuiTextFormat::inspectRead
void GuiTextFormat::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   for( int i = 0; i < MAX_NUM_FONTS; i++ )
   {
      inspector->read( IDITG_FONTNAME_TAG, NULL, NULL, NULL, fontArray[i].tag );
      if( fontArray[i].tag )
         setFont( i, fontArray[i].tag );
   }
}

//@WRITTEN 0x00502340 SimGui::GuiTextFormat::inspectWrite
void GuiTextFormat::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
   for( int i = 0; i < MAX_NUM_FONTS; i++ )
      inspector->write( IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT,
                        IDRES_END_GUI_FNT, fontArray[i].tag );
}

// The original writer emits two zero font tags, ten reserved zero dwords,
// a count of ten, then the ten current font tags before TextFormat::write.
//@WRITTEN 0x005023a0 SimGui::GuiTextFormat::write
Persistent::Base::Error GuiTextFormat::write( StreamIO &sio, int version, int user )
{
   Int32 reservedValue = 0;
   int zeroTag = 0;
   sio.write( Int32( zeroTag ) );
   sio.write( Int32( zeroTag ) );

   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );
   sio.write( reservedValue );

   sio.write( Int32( MAX_NUM_FONTS ) );
   for( int i = 0; i < MAX_NUM_FONTS; i++ )
      sio.write( fontArray[i].tag );

   return Parent::write( sio, version, user );
}

//@WRITTEN 0x005024f8 SimGui::GuiTextFormat::read
Persistent::Base::Error GuiTextFormat::read( StreamIO &sio, int version, int user )
{
   Int32 reservedValue;
   Int32 firstSerializedTag;
   Int32 secondSerializedTag;
   Int32 fontCount;

   sio.read( &firstSerializedTag );
   fontArray[0].tag = firstSerializedTag;

   sio.read( &secondSerializedTag );
   fontArray[1].tag = secondSerializedTag;

   // The writer emits ten reserved zero words here; the reader consumes each.
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );
   sio.read( &reservedValue );

   sio.read( &fontCount );
   if( fontCount > MAX_NUM_FONTS )
      fontCount = MAX_NUM_FONTS;

   for( int i = 0; i < fontCount; i++ )
      sio.read( &fontArray[i].tag );

   return Parent::read( sio, version, user );
}

// Responder-side slot 0 of the table.  OK shows the PlayerManager's next priority message.
//@ 0x0050263c
DWORD GuiPriorityDlgCtrl::onMessage( SimObject *sender, DWORD msg )
{
   if( msg == IDDLG_OK )
   {
      PlayerManager *pm = PlayerManager::get( manager );
      if( pm )
         pm->showNextPriorityMessage();
   }
   return Parent::onMessage( sender, msg );
}

}  // namespace SimGui
