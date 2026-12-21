//
// ssHudSimpleText.cpp -- SimGui::HudSimpleText. Layout:
// SimGui/inc/ssHudControls.h.
//
#include <ssHudControls.h>
#include <darkstar.strings.h>
#include <g_surfac.h>
#include <simResource.h>
#include <soundFX.h>

#define SS_HUD_LABEL_FONT_BOTTOM_PADDING 2
#define SS_HUD_TEXT_COPY_LIMIT 79

namespace SimGui
{

//@WRITTEN 0x0050ec80 SimGui::HudSimpleText::HudSimpleText
HudSimpleText::HudSimpleText()
{
   m_textTag = 0;
   m_text[ 0 ] = 0;
   onSelectedCursorTag = IDCUR_HAND;
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      m_resourceSets[ i ].extent.set( 100, 100 );
      m_resourceSets[ i ].fontTag = 0;
      m_resourceSets[ i ].highlightFontTag = 0;
      m_resourceSets[ i ].textVerticalOffset  = 0;
   }
}

// HudBaseCtrl's store, then the control's extent is the chosen set's and the position is placed
// again from the stored fraction.
//@WRITTEN 0x0050ed10 SimGui::HudSimpleText::setCanvasMeetsMinimumResolution
void HudSimpleText::setCanvasMeetsMinimumResolution( Int32 ok )
{
   Parent::setCanvasMeetsMinimumResolution( ok );
   extent = m_resourceSets[ m_canvasMeetsMinimumResolution ].extent;
   setPositionFraction( m_positionFraction );
}

//@WRITTEN 0x0050ed64 SimGui::HudSimpleText::onAdd
bool HudSimpleText::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   loadFontResources();
   setTagAndCacheText( m_textTag );
   return true;
}

//@WRITTEN 0x0050ed90 SimGui::HudSimpleText::loadFontResources
void HudSimpleText::loadFontResources()
{
   if( m_resourceSets[ LowResolutionResourceSet ].fontTag )
      m_resourceSets[ LowResolutionResourceSet ].font = SimResource::loadByTag(
         manager, m_resourceSets[ LowResolutionResourceSet ].fontTag, true );
   if( m_resourceSets[ LowResolutionResourceSet ].highlightFontTag )
      m_resourceSets[ LowResolutionResourceSet ].highlightFont = SimResource::loadByTag(
         manager, m_resourceSets[ LowResolutionResourceSet ].highlightFontTag, true );
   if( m_resourceSets[ HighResolutionResourceSet ].fontTag )
      m_resourceSets[ HighResolutionResourceSet ].font = SimResource::loadByTag(
         manager, m_resourceSets[ HighResolutionResourceSet ].fontTag, true );
   if( m_resourceSets[ HighResolutionResourceSet ].highlightFontTag )
      m_resourceSets[ HighResolutionResourceSet ].highlightFont = SimResource::loadByTag(
         manager, m_resourceSets[ HighResolutionResourceSet ].highlightFontTag, true );
}

//---------------------------------------------------------------------------------------------
// Clear the tag and the text, then copy up to 0x4f bytes of `text`.
//@WRITTEN 0x0050ee60 SimGui::HudSimpleText::setHudLabelString
void HudSimpleText::setHudLabelString( const char *text )
{
   m_textTag = 0;
   m_text[ 0 ] = 0;
   if( text )
      strncpy( m_text, text, SS_HUD_TEXT_COPY_LIMIT );
}

//---------------------------------------------------------------------------------------------
// Remember the tag, clear the text, and cache the tag's string when it resolves.
//@WRITTEN 0x0050ee88 SimGui::HudSimpleText::setTagAndCacheText
void HudSimpleText::setTagAndCacheText( Int32 tag )
{
   m_textTag = tag;
   m_text[ 0 ] = 0;
   if( m_textTag )
   {
      const char *text = SimTagDictionary::getString( manager, m_textTag );
      if( text )
         strncpy( m_text, text, SS_HUD_TEXT_COPY_LIMIT );
   }
}

//@WRITTEN 0x0050eec4 SimGui::HudSimpleText::onMouseEnter
void HudSimpleText::onMouseEnter( const Event &event )
{
   if( active )
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   Responder::onMouseEnter( event );
}

//@WRITTEN 0x0050eefc SimGui::HudSimpleText::updateTextExtent
void HudSimpleText::updateTextExtent()
{
   if( !m_resourceSets[ LowResolutionResourceSet ].font.operator bool()
       || !m_resourceSets[ HighResolutionResourceSet ].font.operator bool() )
      return;

   m_resourceSets[ LowResolutionResourceSet ].extent.x =
      m_resourceSets[ LowResolutionResourceSet ].font->getStrWidth( m_text );
   m_resourceSets[ LowResolutionResourceSet ].extent.y =
      m_resourceSets[ LowResolutionResourceSet ].font->getHeight() + SS_HUD_LABEL_FONT_BOTTOM_PADDING;
   m_resourceSets[ HighResolutionResourceSet ].extent.x =
      m_resourceSets[ HighResolutionResourceSet ].font->getStrWidth( m_text );
   m_resourceSets[ HighResolutionResourceSet ].extent.y =
      m_resourceSets[ HighResolutionResourceSet ].font->getHeight() + SS_HUD_LABEL_FONT_BOTTOM_PADDING;
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
}


//@WRITTEN 0x0050efc4 SimGui::HudSimpleText::write
Persistent::Base::Error HudSimpleText::write( StreamIO &sio, int version, int user )
{
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      sio.write( m_resourceSets[ i ].fontTag );
      sio.write( m_resourceSets[ i ].highlightFontTag );
      sio.write( m_resourceSets[ i ].textVerticalOffset );
      sio.write( 8, &m_resourceSets[ i ].extent );
   }
   sio.write( m_textTag );
   return Parent::write( sio, version, user );
}

//---------------------------------------------------------------------------------------------
// slot 0.
//@WRITTEN 0x0050f088 SimGui::HudSimpleText::read
Persistent::Base::Error HudSimpleText::read( StreamIO &sio, int version, int user )
{
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      sio.read( &m_resourceSets[ i ].fontTag );
      sio.read( &m_resourceSets[ i ].highlightFontTag );
      sio.read( &m_resourceSets[ i ].textVerticalOffset );
      sio.read( 8, &m_resourceSets[ i ].extent );
   }
   sio.read( &m_textTag );
   return Parent::read( sio, version, user );
}

//@WRITTEN 0x0050f154 SimGui::HudSimpleText::inspectRead
void HudSimpleText::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   inspector->read( IDITG_TEXT_TAG, NULL, NULL, NULL, m_textTag );

   for( Int32 index = 0; index < ResourceSetCount; index++ )
   {

      inspector->readDivider();
      inspector->read( index ? IDITG_HIGH_RES : IDITG_LOW_RES );
      inspector->read( IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_resourceSets[ index ].fontTag );
      inspector->read( IDITG_HL_FONTNAME_TAT, NULL, NULL, NULL, m_resourceSets[ index ].highlightFontTag );
      inspector->read( IDITG_TEXT_V_POS_DELTA, m_resourceSets[ index ].textVerticalOffset );
      inspector->read( IDITG_EXTENT_DIM, m_resourceSets[ index ].extent );
   }

   loadFontResources();
   setTagAndCacheText( m_textTag );
}

//@WRITTEN 0x0050f2a0 SimGui::HudSimpleText::inspectWrite
void HudSimpleText::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
   inspector->write( IDITG_TEXT_TAG, false, IDDAT_BEG_GUI_STR, IDDAT_END_GUI_STR, m_textTag );

   for( Int32 index = 0; index < ResourceSetCount; index++ )
   {

      inspector->writeDivider();
      inspector->write( index ? IDITG_HIGH_RES : IDITG_LOW_RES );
      inspector->write( IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, m_resourceSets[ index ].fontTag );
      inspector->write( IDITG_HL_FONTNAME_TAT, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT,
                        m_resourceSets[ index ].highlightFontTag );
      inspector->write( IDITG_TEXT_V_POS_DELTA, m_resourceSets[ index ].textVerticalOffset );
      inspector->write( IDITG_EXTENT_DIM, m_resourceSets[ index ].extent );
   }
}

//@WRITTEN 0x0050f3f4 SimGui::HudSimpleText::onRender
void HudSimpleText::onRender( GFXSurface *sfc, Point2I offset, const Box2I & )
{
   if( !m_resourceSets[ LowResolutionResourceSet ].font.operator bool()
       || !m_resourceSets[ HighResolutionResourceSet ].font.operator bool() )
      return;

   sfc->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &offset, m_text );
}

} // namespace SimGui
