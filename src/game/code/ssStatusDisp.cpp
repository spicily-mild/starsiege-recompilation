#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssShellControls.h>
#include <grdFile.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

#define STAT_DISP_FPU_CONTROL           0x0f7f
#define STAT_DISP_LABEL_GAP             10      // pixels between the label and the value column
#define STAT_DISP_ROUNDING              0.005f  // added before the two-decimal text loses its last digit
#define STAT_DISP_BUFFER_SIZE           256

namespace SimGui
{

//@WRITTEN 0x004f4920 GuiStatusDisp::GuiStatusDisp
GuiStatusDisp::GuiStatusDisp()
{
   m_enabled = true;
   m_immediate = false;
   m_mode = 1;
   m_value[ 0 ] = 0;
   m_value[ 1 ] = 0;
   m_unitText = 0;
   m_unitTextTag = 0;
   m_shown = true;
   m_valueColumn = 0;
   m_rightAlign = false;
}

// SimpleText's onAdd, then the unit string for the tag the control was read with.
//@WRITTEN 0x004f498c GuiStatusDisp::onAdd
bool GuiStatusDisp::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   replaceResolvedTagString( m_unitTextTag );
   return true;
}

// The unit string goes before the control does.
//@WRITTEN 0x004f49b0 GuiStatusDisp::onRemove
void GuiStatusDisp::onRemove()
{
   delete [] m_unitText;
   Parent::onRemove();
}

// The same, with the bar jumping to the value.
//@WRITTEN 0x004f49cc GuiStatusDisp::setStatBarValueImmediate
void GuiStatusDisp::setStatBarValueImmediate( Int32 slot, Int32 value )
{
   setStatBarValue( slot, (float) value );
   m_immediate = true;
}

// `ret 4`.  Stores a bar's value (rounded to a tenth when it is not negative) and marks the bar dirty.
//@WRITTEN 0x004f49f0 GuiStatusDisp::setStatBarValue
void GuiStatusDisp::setStatBarValue( Int32 slot, float value )
{
   if( slot )
      m_mode = 2;
   m_immediate = false;
   m_value[ slot ] = ( value >= 0.0f )
                     ? (long double) (Int32) ( ( value + 0.05f ) * 10.0f ) * 0.1L
                     : value;
   setUpdate();
}

// Replaces the unit string with a copy of the string of `tag` (none for tag 0).
//@WRITTEN 0x004f4a74 GuiStatusDisp::replaceResolvedTagString
void GuiStatusDisp::replaceResolvedTagString( Int32 tag )
{
   m_unitTextTag = tag;
   delete [] m_unitText;
   if( m_unitTextTag )
   {
      const char *resolved = SimTagDictionary::getString( manager, tag );
      m_unitText = new char[ strlen( resolved ) + 1 ];
      strcpy( m_unitText, resolved );
   }
}

// `ret 4`.  value * 10 as a whole number, with the point put back before its last digit.
//@WRITTEN 0x004f4ae8 GuiStatusDisp::formatTenthsFromFloat
void GuiStatusDisp::formatTenthsFromFloat( char *buffer, float value )
{
   sprintf( buffer, "%d", (Int32) ( value * 10.0f ) );
   Int32 length = strlen( buffer );
   if( length > 2 )
   {
      buffer[ length + 1 ] = 0;
      buffer[ length ] = buffer[ length - 1 ];
      buffer[ length - 1 ] = '.';
   }
}

// The label, then the first value (a tenth, or a whole number after setStatBarValueImmediate; the "none" text for zero), then
// " / maximum" for a pair, then the unit string.  A pair whose first value exceeds its maximum is drawn in the highlight font.
//@WRITTEN 0x004f4b34 GuiStatusDisp::onRender
void GuiStatusDisp::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   m_fpuSetControlState( STAT_DISP_FPU_CONTROL );
   if( m_shown )
   {
      Resource<GFXFont> &labelFont = m_enabled ? hFont : hFontDisabled;
      GFXFont *font = labelFont;
      Int32 labelWidth = 0;
      if( text[ 0 ] )
      {
         labelWidth = font->getStrWidth( text ) + STAT_DISP_LABEL_GAP;
         sfc->drawText_p( font, &offset, text );
      }
      Point2I valueAt( ( m_valueColumn ? m_valueColumn : labelWidth ) + offset.x, offset.y );
      char buffer[ STAT_DISP_BUFFER_SIZE ];
      if( m_value[ 0 ] != 0.0f )
      {
         if( m_immediate )
            sprintf( buffer, "%.0f", (double) m_value[ 0 ] );
         else
         {
            sprintf( buffer, "%.2f", (double) ( m_value[ 0 ] >= 0.0f ? m_value[ 0 ] + STAT_DISP_ROUNDING : m_value[ 0 ] ) );
            labelWidth = strlen( buffer );
            buffer[ labelWidth - 1 ] = 0;
         }
      }
      else
         strcpy( buffer, SimTagDictionary::getString( IDSTR_ADN_NONE ) );
      if( m_rightAlign )
         valueAt.x = offset.x + extent.x - 1 - font->getStrWidth( buffer );
      bool exceeds = m_enabled && m_mode == 2 && m_value[ 1 ] != 0.0f && m_value[ 0 ] > m_value[ 1 ];
      sfc->drawText_p( exceeds ? (GFXFont *) hFontHL : font, &valueAt, buffer );
      valueAt.x += font->getStrWidth( buffer );
      if( m_mode == 2 && m_value[ 1 ] != 0.0f )
      {
         if( m_immediate )
            sprintf( buffer, " / %.0f", (double) m_value[ 1 ] );
         else
         {
            sprintf( buffer, " / %.2f", (double) ( m_value[ 1 ] + STAT_DISP_ROUNDING ) );
            labelWidth = strlen( buffer );
            buffer[ labelWidth - 1 ] = 0;
         }
         sfc->drawText_p( font, &valueAt, buffer );
      }
      if( m_unitText )
         sfc->drawText_p( font, &valueAt, m_unitText );
   }
}

// The unit tag (a range), the value column, the right-align flag; then the unit string again.
//@WRITTEN 0x004f4e2c GuiStatusDisp::inspectRead
void GuiStatusDisp::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_TEXT_TAG, NULL, NULL, NULL, m_unitTextTag );
   insp->read( IDITG_TEXT_TAG, m_valueColumn );
   insp->read( IDITG_TEXT_TAG, m_rightAlign );
   replaceResolvedTagString( m_unitTextTag );
}

//@WRITTEN 0x004f4eb8 GuiStatusDisp::inspectWrite
void GuiStatusDisp::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_TEXT_TAG, false, IDDAT_BEG_GUI_STR, IDDAT_END_GUI_STR, m_unitTextTag );
   insp->write( IDITG_TEXT_TAG, m_valueColumn );
   insp->write( IDITG_TEXT_TAG, m_rightAlign );
}

// Reads and discards 5 leading values, then the base.
//@WRITTEN 0x004f4f50 GuiStatusDisp::read
Persistent::Base::Error GuiStatusDisp::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   Int32 flag;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &flag );
   m_rightAlign = ( flag != 0 );
   sio.read( &m_valueColumn );
   sio.read( &m_unitTextTag );

   return Parent::read( sio, version, user );
}

// Two zero dwords, the right-align flag, the value column and the unit tag; then the base.
//@WRITTEN 0x004f4fe0 GuiStatusDisp::write
Persistent::Base::Error GuiStatusDisp::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( (Int32) m_rightAlign );
   sio.write( m_valueColumn );
   sio.write( m_unitTextTag );
   return Parent::write( sio, version, user );
}

}  // namespace SimGui
