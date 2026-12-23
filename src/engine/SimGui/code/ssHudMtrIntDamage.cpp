//
// ssHudMtrIntDamage.cpp -- SimGui::HudMtrIntDamage.  Layout and
// evidence: SimGui/inc/ssHudControls.h.
//
// The internal-damage list of the HUD: a title line and, below it, one "<part>: <percent>" line for each of the
// vehicle's damage entries (codes above 0x3f, less 0x40 and 0x43) that is below full health.  The lines are
// TextWrap children of a plain container Control; the children are pooled, reused from one refresh to the next.
//
// This is also the element the part-destruction walk reaches: refreshHudElementsInGroup( hud, 12 ) finds the
//
#include <simAction.h>
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudControls.h>
#include <simGuiTextWrap.h>
#include <g_surfac.h>
#include <ssVehicleClass.h>

#define HUD_INTDMG_BORDER_COLOR          0xf6
#define HUD_INTDMG_BACKGROUND_COLOR      0xf7
#define HUD_INTDMG_TEXT_SPACING          4       // below the title line, and before the first readout
#define HUD_INTDMG_FRAME_PADDING         6       // the control is this much larger than the text container
#define HUD_INTDMG_TEXT_INSET            3       // text container position, and the divider line below the title
#define HUD_INTDMG_EMPTY_HEIGHT          10      // text container height with no children
#define HUD_INTDMG_STATE_WARNED          0x400UL


namespace SimGui
{

//@WRITTEN 0x00525df0 SimGui::HudMtrIntDamage::HudMtrIntDamage
HudMtrIntDamage::HudMtrIntDamage()
{
   m_options.clear();
   m_options.push_back( (OptionType) 8 );
   m_options.push_back( (OptionType) 7 );
   m_textContainer = 0;
   m_resolutionSlots[ 0 ].tag = IDFNT_HUD_LOW_RES_DIM;
   m_resolutionSlots[ 0 ].f0C = 0;
   m_resolutionSlots[ 0 ].pos.set( 0xa0, 0 );
   m_resolutionSlots[ 1 ].tag = IDFNT_HUD_HIGH_RES_DIM;
   m_resolutionSlots[ 1 ].f0C = 0;
   m_resolutionSlots[ 1 ].pos.set( 0xd2, 0 );
}

//---------------------------------------------------------------------------------------------
// Add the base, make the container with the title line (the pooled text child, centred, sized to
// its text), collect the damage codes to watch (all above 0x3f, less 0x43 and 0x40), and ask for a refresh.
static inline void collectDamageCodes( Vector<int> &codes, Damage &damage )
{
   damage.collectCodesAbove0x3f( codes );
}

//@WRITTEN 0x00525ee4 SimGui::HudMtrIntDamage::onAdd
bool HudMtrIntDamage::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_textContainer = new Control;
   manager->addObject( m_textContainer );
   addObject( m_textContainer );
   m_textContainer->setStable( true );
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );

   SimObjectList::iterator cursor = m_textContainer->begin();
   TextWrap *title = acquirePooledTextWrap( cursor, 0 );
   title->setText( SimTagDictionary::getString( IDSTR_ADN_INT_STATUS ) );
   title->alignment = TextWrap::CenterJustify;
   title->extent.y = title->getMinYExtent();
   m_textContainer->extent.y += HUD_INTDMG_TEXT_SPACING;

   collectDamageCodes( m_bindingCodes, m_watchedVehicle->esDamageRecord );
   m_readoutDirty = true;

   for( Int32 i = 0; i < m_bindingCodes.size(); i++ )
   {
      if( m_bindingCodes[ i ] == 0x43 || m_bindingCodes[ i ] == 0x40 )
      {
         m_bindingCodes.erase( i );
         i--;
      }
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// slot 14.  HudMtrCtrl::onRemove and nothing else.
//@WRITTEN 0x005260b0 SimGui::HudMtrIntDamage::onRemove
void HudMtrIntDamage::onRemove()
{
   Parent::onRemove();
}

//@WRITTEN 0x005260b8 SimGui::HudMtrIntDamage::saveLayoutSettings
void HudMtrIntDamage::saveLayoutSettings()
{
   Parent::saveLayoutSettings();
}

//@WRITTEN 0x005260c0 SimGui::HudMtrIntDamage::loadLayoutSettings
void HudMtrIntDamage::loadLayoutSettings()
{
   Parent::loadLayoutSettings();
}

// HudBaseCtrl's store of the resolution (this is setCanvasMeetsMinimumResolution), then the
// control's size from the resolution's record, the text container moved to its inset and sized
// to match, every text child given the font, and the layout.
//@WRITTEN 0x005260c8 SimGui::HudMtrIntDamage::setCanvasMeetsMinimumResolution
void HudMtrIntDamage::setCanvasMeetsMinimumResolution( Int32 ok )
{
   HudBaseCtrl::setCanvasMeetsMinimumResolution( ok );
   extent = m_resolutionSlots[ m_canvasMeetsMinimumResolution ].pos;

   if( m_textContainer )
   {
      m_textContainer->position.set( HUD_INTDMG_TEXT_INSET, HUD_INTDMG_TEXT_INSET );
      m_textContainer->extent.set( extent.x - HUD_INTDMG_FRAME_PADDING, extent.y - HUD_INTDMG_FRAME_PADDING );

      SimObjectList::iterator child = m_textContainer->begin();
      while( child < m_textContainer->end() )
      {
         TextWrap *wrap = dynamic_cast<TextWrap *>( *child );
         wrap->extent.x = m_textContainer->extent.x;
         wrap->setFont( m_resolutionSlots[ m_canvasMeetsMinimumResolution ].tag );
         ++child;
      }
   }
   layoutTextChildren();
}

//---------------------------------------------------------------------------------------------
// Stack the text children in the container (the first at 0, the rest below it, with a gap after the
// title), size each to its text, size the container to them (10 when empty), then put the container at the inset
// (plus the resolution's vertical offset).
//@WRITTEN 0x005261b4 SimGui::HudMtrIntDamage::layoutTextChildren
void HudMtrIntDamage::layoutTextChildren()
{
   if( !m_textContainer )
      return;

   Int32 y = 0;
   SimObjectList::iterator child = m_textContainer->begin();
   while( child < m_textContainer->end() )
   {
      TextWrap *wrap = dynamic_cast<TextWrap *>( *child );
      wrap->position.set( 0, y );
      wrap->extent.y = wrap->getMinYExtent();
      if( y == 0 )
         y += HUD_INTDMG_TEXT_SPACING;
      y += wrap->extent.y;
      ++child;
   }

   if( m_textContainer->size() == 0 )
      m_textContainer->extent.y = HUD_INTDMG_EMPTY_HEIGHT;
   else
      m_textContainer->extent.y = y;

   m_textContainer->position.set( HUD_INTDMG_TEXT_INSET, HUD_INTDMG_TEXT_INSET );
   m_textContainer->position.y += m_resolutionSlots[ m_canvasMeetsMinimumResolution ].f0C;
}

// Modes 7 and 8 store the layout word and save; any other mode is the base class's.
//@WRITTEN 0x00526318 SimGui::HudMtrIntDamage::setHudDisplayMode
void HudMtrIntDamage::setHudDisplayMode( Int32 mode )
{
   switch( mode )
   {
      case OptionInnerBackground:
         m_layoutSettings[ 0 ] = 1;
         saveLayoutSettings();
         return;
      case OptionSolidBackground:
         m_layoutSettings[ 0 ] = 2;
         saveLayoutSettings();
         return;
   }
   Parent::setHudDisplayMode( mode );
}

//@WRITTEN 0x00526350 SimGui::HudMtrIntDamage::getHudDisplayMode
Int32 HudMtrIntDamage::getHudDisplayMode()
{
   return m_layoutSettings[ 0 ] == 2 ? OptionSolidBackground : OptionInnerBackground;
}

//---------------------------------------------------------------------------------------------
// slot 43.  Rebuild the readout when asked to, show the control unless only the title is left and
// the HUD is not interactive, and hide it again in phase mode 2.
//@WRITTEN 0x00526364 SimGui::HudMtrIntDamage::onPreRender
void HudMtrIntDamage::onPreRender()
{
   if( m_readoutDirty )
      updatePercentReadout( &m_watchedVehicle->esDamageRecord );
   m_readoutDirty = false;

   setVisible( !( m_textContainer->size() == 1 && !m_isInteractive ) );
   if( m_phaseMode == 2 )
      setVisible( false );
}

//---------------------------------------------------------------------------------------------
// slot 30.  Draw the base, then while shown: the translucent background (layout bit 2), a frame with
// a divider under the title line, and the children.
//@WRITTEN 0x005263cc SimGui::HudMtrIntDamage::onRender
void HudMtrIntDamage::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   Parent::onRender( surface, offset, updateRect );
   if( m_isShown )
   {
      RectI bounds( offset.x + 1, offset.y + 1, offset.x + extent.x - 2, offset.y + extent.y - 2 );
      surface->setHazeSource( GFX_HAZE_NONE );
      surface->setShadeSource( GFX_SHADE_NONE );
      surface->setFillMode( GFX_FILL_CONSTANT );
      surface->setAlphaSource( GFX_ALPHA_CONSTANT );
      surface->setConstantAlpha( SS_HUD_OVERLAY_OPACITY );
      if( m_layoutSettings[ 0 ] & 2 )
         surface->drawRect2d_f( &bounds, HUD_INTDMG_BACKGROUND_COLOR );
      surface->setAlphaSource( GFX_ALPHA_NONE );

      Point2I topLeft;
      topLeft = bounds.upperL;
      Point2I bottomLeft( topLeft.x, bounds.lowerR.y );
      Point2I bottomRight;
      bottomRight = bounds.lowerR;
      Point2I topRight( bounds.lowerR.x, topLeft.y );
      surface->drawLine2d( &topLeft, &bottomLeft, HUD_INTDMG_BORDER_COLOR );
      surface->drawLine2d( &bottomLeft, &bottomRight, HUD_INTDMG_BORDER_COLOR );
      surface->drawLine2d( &bottomRight, &topRight, HUD_INTDMG_BORDER_COLOR );
      surface->drawLine2d( &topRight, &topLeft, HUD_INTDMG_BORDER_COLOR );

      Control *text = (Control *) m_textContainer->front();
      topLeft.y += text->extent.y + HUD_INTDMG_TEXT_INSET;
      topRight.y += text->extent.y + HUD_INTDMG_TEXT_INSET;
      surface->drawLine2d( &topLeft, &topRight, HUD_INTDMG_BORDER_COLOR );
      renderChildControls( surface, offset, updateRect );
   }
}

//---------------------------------------------------------------------------------------------
// The next text child of the container at the cursor, which moves on; when the pool is used up, a
// new TextWrap in the resolution's font, at (0, y) and as wide as the container, added to the manager and the
// container (which grows by its height), and the cursor is left at the end.
//@WRITTEN 0x0052656c SimGui::HudMtrIntDamage::acquirePooledTextWrap
TextWrap *HudMtrIntDamage::acquirePooledTextWrap( SimObjectList::iterator &cursor, Int32 y )
{
   TextWrap *wrap;
   if( cursor < m_textContainer->end() )
   {
      wrap = (TextWrap *) *cursor;
      ++cursor;
   }
   else
   {
      wrap = new TextWrap;
      manager->addObject( wrap );
      wrap->setFont( m_resolutionSlots[ m_canvasMeetsMinimumResolution ].tag );
      wrap->setLineSpacing( 0 );
      wrap->extent.x = m_textContainer->extent.x;
      wrap->position.set( 0, y );
      m_textContainer->addObject( wrap );
      m_textContainer->extent.y += wrap->extent.y;
      cursor = m_textContainer->end();
   }
   return wrap;
}

//@WRITTEN 0x00526640 SimGui::HudMtrIntDamage::refreshHud
void HudMtrIntDamage::refreshHud()
{
   m_readoutDirty = true;
}

//---------------------------------------------------------------------------------------------
// Rewrite the list: the title child first, then one "<name>: <percent>" line for each watched code
// whose entry is under 0.9999 of its maximum (the first such makes the vehicle say so once), children beyond the
// ones used are removed and deleted, and the container and the control are sized around what is left.
//@WRITTEN 0x00526648 SimGui::HudMtrIntDamage::updatePercentReadout
void HudMtrIntDamage::updatePercentReadout( Damage *damage )
{
   Int32 y = 0;
   m_textContainer->extent.y = 0;
   SimObjectList::iterator cursor = m_textContainer->begin();
   TextWrap *wrap = acquirePooledTextWrap( cursor, y );
   y += wrap->extent.y + HUD_INTDMG_TEXT_SPACING;
   bool listed = false;

   for( Int32 i = 0; i < m_bindingCodes.size(); i++ )
   {
      Damage::Component *entry = damage->findEntryByCode( m_bindingCodes[ i ] );
      if( entry->curHits < 0.9999f * entry->maxHits )
      {
         if( !m_watchedVehicle->vehicleStateFlags.test( HUD_INTDMG_STATE_WARNED ) )
         {
            m_watchedVehicle->vehicleStateFlags |= HUD_INTDMG_STATE_WARNED;
            m_watchedVehicle->postTeamAdjustedChatMessage( IDCV_DAM_INTERNAL, 0 );
         }
         listed = true;
         wrap = acquirePooledTextWrap( cursor, y );

         const char *name;
         if( entry->displayText )
            name = entry->displayText;
         else if( entry->tag != -1 )
            name = SimTagDictionary::getString( manager, entry->tag );
         else
            name = SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
         char text[ 128 ];
         sprintf( text, "%s: %i%", name, (Int32) ( entry->curHits / entry->maxHits * 100.0f ) );
         wrap->setText( text );
         wrap->extent.y = wrap->getMinYExtent();
         y += wrap->extent.y;
      }
   }

   while( m_textContainer->end() != cursor )
   {
      SimObject *child = *cursor;
      m_textContainer->removeObject( child );
      manager->deleteObject( child );
   }

   m_textContainer->extent.y = y;
   if( !listed )
      m_textContainer->extent.y += wrap->extent.y;
   extent.y = m_textContainer->extent.y + HUD_INTDMG_FRAME_PADDING;
}

}  // namespace SimGui
