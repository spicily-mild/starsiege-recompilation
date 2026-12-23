//
// ssHudMeterCheckBox.cpp -- SimGui::HudMeterCheckBox. Layout:
// SimGui/inc/ssHudControls.h.
//
#include <ssHudControls.h>
#include <g_surfac.h>
#include "simGame.h"
#include <ssHudManager.h>
#include <grdFile.h>

#define SS_HUD_OPTION_LOW_TEXT_OFFSET 40
#define SS_HUD_OPTION_HIGH_TEXT_OFFSET 60

namespace SimGui
{

//---------------------------------------------------------------------------------------------
// HudSimpleText() and its resources, the active flag, localized value offsets,
// and the low/high normal/highlight font tags.
//@WRITTEN 0x0050dd24 SimGui::HudMeterCheckBox::HudMeterCheckBox
HudMeterCheckBox::HudMeterCheckBox()
{
   active = true;
   m_hudElementId = 0;
   m_localizedTextOffset[ LowResolutionResourceSet ] =
      Console->getIntVariable( "$Localize::HudPrefOffset_LR", SS_HUD_OPTION_LOW_TEXT_OFFSET );
   m_localizedTextOffset[ HighResolutionResourceSet ] =
      Console->getIntVariable( "$Localize::HudPrefOffset_HR", SS_HUD_OPTION_HIGH_TEXT_OFFSET );
   m_resourceSets[ LowResolutionResourceSet ].fontTag = IDFNT_HUD_LOW_RES_DIM;
   m_resourceSets[ LowResolutionResourceSet ].highlightFontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[ HighResolutionResourceSet ].fontTag = IDFNT_HUD_HIGH_RES_DIM;
   m_resourceSets[ HighResolutionResourceSet ].highlightFontTag = IDFNT_HUD_HIGH_RES;
}

static inline Int32 hudElementCaptionTag( Int32 id ) { return HudManager::ElementTable[ id ].helpTag; }

//@WRITTEN 0x0050ddac SimGui::HudMeterCheckBox::setHudElement
void HudMeterCheckBox::setHudElement( Int32 elementId )
{
   m_hudElementId = elementId;
   m_textTag = hudElementCaptionTag( m_hudElementId );
}

// Advances to the next option in the target meter's own vector.
//@WRITTEN 0x0050ddcc SimGui::HudMeterCheckBox::onAction
void HudMeterCheckBox::onAction()
{
   HudManager *hudManager = dynamic_cast<HudManager *>( manager->findObject( HudManagerObjectId ) );
   if( !hudManager )
      return;

   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
      hudManager->findControlWithTag( HudManager::ElementTable[ m_hudElementId ].tag ) );
   if( !meter )
      return;

   Vector<OptionType> *options = meter->options();
   Int32 displayMode = meter->getHudDisplayMode();
   Int32 index;
   for( index = 0; index < options->size(); index++ )
      if( (*options)[ index ] == displayMode )
         break;
   index++;
   if( index >= options->size() )
      index = 0;
   meter->setHudDisplayMode( (*options)[ index ] );
}

// Draws the inherited row caption, then the target meter's current option string, using the
// active control's hover state to choose its highlight font.
//@WRITTEN 0x0050de9c SimGui::HudMeterCheckBox::onRender
void HudMeterCheckBox::onRender( GFXSurface *surface, Point2I offset, const Box2I & )
{
   HudManager *hudManager = dynamic_cast<HudManager *>( manager->findObject( HudManagerObjectId ) );
   if( !hudManager )
      return;

   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
      hudManager->findControlWithTag( HudManager::ElementTable[ m_hudElementId ].tag ) );
   if( !meter )
      return;

   Resource<GFXFont> *fontResource = stateOver
      ? &m_resourceSets[ m_canvasMeetsMinimumResolution ].highlightFont
      : &m_resourceSets[ m_canvasMeetsMinimumResolution ].font;
   GFXFont *font = *fontResource;
   if( !font )
      return;

   surface->drawText_p( font, &offset, m_text );

   Point2I optionOffset( m_localizedTextOffset[ m_canvasMeetsMinimumResolution ], 0 );
   optionOffset += offset;
   Int32 mode = meter->getHudDisplayMode();
   const char *optionText = 0;
   switch( mode )
   {
      case OptionOn: optionText = SimTagDictionary::getString( IDSTR_OPT_ON ); break;
      case OptionOff: optionText = SimTagDictionary::getString( IDSTR_OPT_OFF ); break;
      case OptionRotate: optionText = SimTagDictionary::getString( IDSTR_OPT_ROTATE ); break;
      case OptionAnimate: optionText = SimTagDictionary::getString( IDSTR_OPT_ANIMATE ); break;
      case OptionRotateAndAnimate: optionText = SimTagDictionary::getString( IDSTR_OPT_ROT_N_ANIM ); break;
      case OptionTrack: optionText = SimTagDictionary::getString( IDSTR_OPT_TRACK ); break;
      case OptionTrackAndAnimate: optionText = SimTagDictionary::getString( IDSTR_OPT_TRACK_N_ANIM ); break;
      case OptionSolidBackground: optionText = SimTagDictionary::getString( IDSTR_OPT_SOLID ); break;
      case OptionInnerBackground: optionText = SimTagDictionary::getString( IDSTR_OPT_INNER_SOLID ); break;
      case OptionBackground: optionText = SimTagDictionary::getString( IDSTR_OPT_BACKGROUND ); break;
   }
   surface->drawText_p( font, &optionOffset, optionText );
}

} // namespace SimGui
