#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <guiHeadAnimate.h>
#include <ssCampaignSquadState.h>
#include <simGuiTextWrap.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui
{

//@WRITTEN 0x004dbce8 GuiPilotSummaryCtrl::GuiPilotSummaryCtrl
GuiPilotSummaryCtrl::GuiPilotSummaryCtrl()
{
   pilotName = NULL;
}

//@WRITTEN 0x004dbd0c GuiPilotSummaryCtrl::~GuiPilotSummaryCtrl
GuiPilotSummaryCtrl::~GuiPilotSummaryCtrl()
{
}

//@WRITTEN 0x004dbd40 GuiPilotSummaryCtrl::load
void GuiPilotSummaryCtrl::load( const char *name )
{
   Point2I newExtent;
   bool otherRace;
   StringTableEntry entry = stringTable.insert( name, false );
   if( entry == pilotName )
      return;
   pilotName = entry;
   CampaignState *pilot = 0;
   const char *empty = SimTagDictionary::getString( manager, IDSTR_NA );
   if( !name )
      return;
   for( CampaignState **p = gCampaignRoster.records.begin(); p < gCampaignRoster.records.end(); p++ )
   {
      if( !stricmp( ( *p )->name, name ) )
      {
         pilot = *p;
         break;
      }
   }
   if( !pilot )
      return;

   otherRace = stricmp( pilot->race, SimTagDictionary::getString( manager, IDSTR_RACE_CYBRID ) ) != 0;

   GuiHeadAnimate *head = (GuiHeadAnimate *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_ANIMATE_HEAD );
   head->loadSmackerMovie( pilot->headMedia );
   head->setSeekToEnd( true );

   Control *ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_NAME );
   ( (SimpleText *) ctl )->setText( pilot->name ? pilot->name : empty );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TXT_CALLSIGN );
   if( otherRace )
   {
      ctl->setVisible( true );
      ( (SimpleText *) ctl )->setText( pilot->callsign ? pilot->callsign : empty );
   }
   else
      ctl->setVisible( false );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_REPUTATION );
   if( root->getContentControl()->getTag() == IDGUI_SP_MAIN )
      ctl->position.x = otherRace ? 0x92 : 0x92 - 0x1f;
   ctl->extent.set( 0x12c, 0x10 );
   ctl->resize( ctl->position, ctl->extent );
   ( (SimpleText *) ctl )->setText( pilot->pilotRankLabel() ? pilot->pilotRankLabel() : empty );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_PILOT );
   ( (SimpleText *) ctl )->setText( pilot->pilotSkillLabel() ? pilot->pilotSkillLabel() : empty );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_GUNNER );
   ( (SimpleText *) ctl )->setText( pilot->pilotAccuracyLabel() ? pilot->pilotAccuracyLabel() : empty );

   char text[ 50 ];
   sprintf( text, "%d", pilot->combatDrops );
   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_DROPS );
   ( (SimpleText *) ctl )->setText( text );
   sprintf( text, "%d", pilot->kills );
   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_KILLS );
   ( (SimpleText *) ctl )->setText( text );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_BIRTHDATE );
   ( (SimpleText *) ctl )->setText( otherRace ? SimTagDictionary::getString( manager, IDSTR_BIRTHDATE ) : SimTagDictionary::getString( manager, IDSTR_BOOTDATE ) );

   Int32 y = ctl->position.y + ctl->extent.y - 8;
   TextWrap *wrap = (TextWrap *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_WRP_BIRTHDATE );
   wrap->setText( pilot->birthDate ? pilot->birthDate : empty );
   wrap->resize( Point2I( wrap->position.x, y ), Point2I( wrap->extent.x, wrap->getMinYExtent() + 5 ) );
   y = wrap->getMinYExtent() + wrap->position.y + 5;

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_BIRTHPLANET );
   ctl->setVisible( false );
   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_WRP_BIRTHPLANET );
   ctl->setVisible( false );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_PERSONALITY );
   ctl->resize( Point2I( ctl->position.x, y ), ctl->extent );
   y = ctl->position.y + ctl->extent.y - 3;

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_PERSONALITY );
   ( (SimpleText *) ctl )->setText( pilot->personality ? pilot->personality : empty );
   ctl->resize( Point2I( ctl->position.x, y ), ctl->extent );
   y = ctl->position.y + ctl->extent.y + 1;

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_OCCUPATION );
   ctl->setVisible( !otherRace );
   if( !otherRace )
   {
      ( (SimpleText *) ctl )->setText( SimTagDictionary::getString( manager, IDSTR_AFFILIATION ) );
      ctl->resize( Point2I( ctl->position.x, y ), ctl->extent );
      y = ctl->position.y + ctl->extent.y - 3;
   }

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TXT_OCCUPATION );
   ctl->setVisible( !otherRace );
   if( !otherRace )
   {
      ( (SimpleText *) ctl )->setText( pilot->affiliation ? pilot->affiliation : empty );
      ctl->resize( Point2I( ctl->position.x, y ), ctl->extent );
      y = ctl->position.y + ctl->extent.y + 3;
   }

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_REDACTOR );
   ctl->setVisible( false );
   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_WRP_REDACTOR );
   ctl->setVisible( false );

   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_LBL_BIO );
   ctl->resize( Point2I( ctl->position.x, y ), ctl->extent );
   y = ctl->position.y + ctl->extent.y - 5;

   TextFormat *bio = (TextFormat *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_FORMAT_BIO );
   bio->formatControlString( pilot->bioRichText ? pilot->bioRichText : empty, bio->extent.x );
   newExtent.set( bio->extent.x, bio->getHeight() );
   bio->resize( Point2I( bio->position.x, y ), newExtent );

   newExtent.set( extent.x, bio->position.y + bio->extent.y );
   resize( position, newExtent );
   bio->setUpdate();
   ScrollCtrl *scroll = (ScrollCtrl *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_SCROLL );
   scroll->scrollTo( 0.0f, 0.0f );
}

}  // namespace SimGui
