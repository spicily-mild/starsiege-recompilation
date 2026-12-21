//
// ssGuiMisBriefController.cpp -- SimGui::GuiMisBriefController ('GCmb'), the campaign mission briefing screen's control.  The class is declared in
// inc/ssGuiMisBriefController.h; its tag is registered at the end of simGuiPersTags.cpp.
//
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simAction.h>
#include <grdFile.h>
#include "guiMisBriefController.h"
#include "guiTextWrap.h"
#include "guiButton.h"
#include "ssShellControls.h"
#include "ssMissionBriefState.h"
#include "ssCampaignSquadState.h"
#include "guiBitmapCtrl.h"
#include "fearGuiSmacker.h"


#define MIS_BRIEF_TEXT_WIDTH_INSET     8      // the objective list is 8 narrower than its container
#define MIS_BRIEF_OBJECTIVE_X          6
#define MIS_BRIEF_OBJECTIVE_V_DELTA    5      // the text's vertical offset inside its line
#define MIS_BRIEF_HEADING_HEIGHT       0x16
#define MIS_BRIEF_DROP_HEADING_HEIGHT  0x12
#define MIS_BRIEF_DROP_GAP             5
#define MIS_BRIEF_DROP_BUTTON_X        10
#define MIS_BRIEF_DROP_BUTTON_WIDTH    0x14
#define MIS_BRIEF_DROP_BUTTON_HEIGHT   0xf
#define MIS_BRIEF_DROP_TEXT_X          0x1e
#define MIS_BRIEF_MEDIA_BUFFER_SIZE    256

extern void setShellMusicMode( bool playing );
extern void formatCampaignDate( Int32 date, char *text );

namespace SimGui
{

//@WRITTEN 0x004fefe8 SimGui::GuiMisBriefController::GuiMisBriefController
GuiMisBriefController::GuiMisBriefController()
{
   m_voiceHandle = 0;
}

// The implicit destructor: Control's.
//@WRITTEN 0x004ceb30 SimGui::GuiMisBriefController::~GuiMisBriefController
// (no body: the compiler-generated destructor calls ~Control, then operator delete when asked to)

//@WRITTEN 0x004ff00c SimGui::GuiMisBriefController::onAdd
bool GuiMisBriefController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   return true;
}

//@WRITTEN 0x004ff024 SimGui::GuiMisBriefController::onRemove
void GuiMisBriefController::onRemove()
{
   if( m_voiceHandle )
   {
      Sfx::Manager::Stop( manager, m_voiceHandle );
      m_voiceHandle = 0;
   }
   Parent::onRemove();
}

// Showing the control shows the briefing page; hiding it stops the movie and the voice.
//@WRITTEN 0x004ff06c SimGui::GuiMisBriefController::setVisible
void GuiMisBriefController::setVisible( bool visState )
{
   if( isVisible() != visState )
   {
      Parent::setVisible( visState );
      if( visState )
         showMissionBriefing();
      else
      {
         SimGui::SmackerCtrl *movie = (SimGui::SmackerCtrl *) findControlWithTag( IDSPB_SMK_VIEW );
         movie->close();
         Sfx::Manager::Stop( manager, m_voiceHandle );
         m_voiceHandle = 0;
      }
   }
}

//@WRITTEN 0x004ff0f4 SimGui::GuiMisBriefController::onWake
void GuiMisBriefController::onWake()
{
   loadMissionFields();
   buildObjectiveControls();
   focusDropPointEntry( Console->getIntVariable( "$Client::DropPoint", 0 ) );
   showMissionBriefing();
}

// Puts the current mission's campaign, name, planet, location and date, and its long description, into the briefing page.
//@WRITTEN 0x004ff128 SimGui::GuiMisBriefController::loadMissionFields
void GuiMisBriefController::loadMissionFields()
{
   char date[32];

   if( gSsCurrentMissionBrief )
   {
      GuiTextFormat *description = dynamic_cast<GuiTextFormat *>( findControlWithTag( IDSPB_BRIEFING_VIEW ) );
      if( description )
      {
         description->setFont( 0, IDFNT_LUCIDA_9_3 );
         description->setFont( 1, IDFNT_LUCIDA_9_5 );
         description->formatControlString( gSsCurrentMissionBrief->longDescRichText, description->extent.x );
         description->extent.y = description->getHeight();
         description->resize( description->position, description->extent );
      }
      SimpleText *field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_CAMPAIGN ) );
      if( field )
         field->setText( gSsCurrentMissionBrief->campaign );
      field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_MISSION ) );
      if( field )
         field->setText( gSsCurrentMissionBrief->title );
      field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_PLANET ) );
      if( field )
      {
         if( gSsCurrentMissionBrief->planet )
         {
            // The earthlike planets are all shown as Earth; the others under their own name, Venus for any other.
            bool earth = false;
            if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_ICE ) ) == 0 )
               earth = true;
            if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_DESERT ) ) == 0 )
               earth = true;
            if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_TEMPERATE ) ) == 0 )
               earth = true;
            if( earth )
               field->setText( SimTagDictionary::getString( IDSTR_PLANET_EARTH ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MARS ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MARS ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_EUROPA ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_EUROPA ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MERCURY ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MERCURY ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MOON ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MOON ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_PLUTO ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_PLUTO ) );
            else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_TITAN ) ) == 0 )
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_TITAN ) );
            else
               field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_VENUS ) );
         }
         else
            field->setText( "" );
      }
      field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_LOCATION ) );
      if( field )
         field->setText( gSsCurrentMissionBrief->location );
      field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_DATE ) );
      if( field )
      {
         formatCampaignDate( gCampaignRoster.campaign->curDate, date );
         field->setText( date );
      }
   }
}

// Builds the objectives page: a heading and one GuiTextWrap per active primary objective, the same for the secondary ones, and, when the
// mission has more than one drop point, a panel of drop point buttons with their descriptions.  `$Gui::NoAutoCreate` skips all of it.
//@WRITTEN 0x004ff550 SimGui::GuiMisBriefController::buildObjectiveControls
void GuiMisBriefController::buildObjectiveControls()
{
   if( !Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
   {
      Control *pane = findControlWithTag( IDSPB_OBJ_LIST_SC_PANE );
      Control *list = findControlWithTag( IDSPB_OBJ_ACTIVE_ARRAY );
      Int32 i;
      {
         bool first = true;
         for( i = 0; i < gSsPrimaryObjectives.size(); i++ )
         {
            if( SimTagDictionary::getString( IDSTR_OBJ_ACTIVE ) == gSsPrimaryObjectives[ i ]->status )
            {
               if( first )
               {
                  SimpleText *heading = new SimpleText;
                  manager->addObject( heading );
                  heading->setFont( IDFNT_LUCIDA_9_3 );
                  heading->setText( SimTagDictionary::getString( IDSTR_LIST_PRIMARY_OBJS ) );
                  heading->position.x = 0;
                  heading->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
                  heading->extent.y = MIS_BRIEF_HEADING_HEIGHT;
                  list->addObject( heading );
                  first = false;
               }
               GuiTextWrap *text = new GuiTextWrap;
               manager->addObject( text );
               text->textVPosDelta = MIS_BRIEF_OBJECTIVE_V_DELTA;
               text->position.x = MIS_BRIEF_OBJECTIVE_X;
               text->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
               text->m_entryKey = i + 1;
               text->message = IDSPB_OBJ_ACTIVE_ARRAY;
               text->setFont( IDFNT_LUCIDA_9_2 );
               text->setText( gSsPrimaryObjectives[ i ]->longTxt );
               text->extent.y = text->getMinYExtent();
               list->addObject( text );
            }
         }
      }
      {
         bool firstSecondary = true;
         for( i = 0; i < gSsSecondaryObjectives.size(); i++ )
         {
            if( SimTagDictionary::getString( IDSTR_OBJ_ACTIVE ) == gSsSecondaryObjectives[ i ]->status )
            {
               if( firstSecondary )
               {
                  SimpleText *heading = new SimpleText;
                  manager->addObject( heading );
                  heading->setFont( IDFNT_LUCIDA_9_3 );
                  heading->setText( SimTagDictionary::getString( IDSTR_LIST_SECONDARY_OBJS ) );
                  heading->position.x = 0;
                  heading->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
                  heading->extent.y = MIS_BRIEF_HEADING_HEIGHT;
                  list->addObject( heading );
                  firstSecondary = false;
               }
               GuiTextWrap *text = new GuiTextWrap;
               manager->addObject( text );
               text->textVPosDelta = MIS_BRIEF_OBJECTIVE_V_DELTA;
               text->position.x = MIS_BRIEF_OBJECTIVE_X;
               text->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
               text->m_entryKey = -( i + 1 );
               text->message = IDSPB_OBJ_ACTIVE_ARRAY;
               text->setFont( IDFNT_LUCIDA_9_2 );
               text->setText( gSsSecondaryObjectives[ i ]->longTxt );
               text->extent.y = text->getMinYExtent();
               list->addObject( text );
            }
         }
      }
      pane->extent.y = list->position.y + list->extent.y;
      if( gSsMissionDropPoints.size() > 1 )
      {
         Control *panel = new Control;
         manager->addObject( panel );
         panel->setTag( IDSPB_DROP_POINT_LIST );
         panel->position.set( list->position.x, pane->extent.y );
         panel->extent.x = list->extent.x;
         pane->addObject( panel );

         SimpleText *heading = new SimpleText;
         manager->addObject( heading );
         panel->addObject( heading );
         heading->setFont( IDFNT_LUCIDA_9_3 );
         heading->setText( SimTagDictionary::getString( IDSTR_DROP_POINTS ) );
         heading->position.set( 0, 0 );
         heading->extent.set( panel->extent.x, MIS_BRIEF_DROP_HEADING_HEIGHT );

         Int32 y = heading->extent.y + MIS_BRIEF_DROP_GAP;
         for( Int32 i = 0; i < gSsMissionDropPoints.size(); i++ )
         {
            GuiButton *button = new GuiButton;
            manager->addObject( button );
            panel->addObject( button );
            button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX );
            button->setText( "" );
            button->m_unidentifiedFlagC = true;
            button->message = IDSPB_DROP_POINT_BTN;
            button->m_chatEntryClientId = i;
            Point2I buttonPosition, buttonExtent;
            buttonExtent.x = MIS_BRIEF_DROP_BUTTON_WIDTH;
            buttonExtent.y = MIS_BRIEF_DROP_BUTTON_HEIGHT;
            buttonPosition.set( MIS_BRIEF_DROP_BUTTON_X, y + MIS_BRIEF_DROP_GAP );
            button->resize( buttonPosition, buttonExtent );

            GuiTextWrap *text = new GuiTextWrap;
            manager->addObject( text );
            panel->addObject( text );
            text->position.set( MIS_BRIEF_DROP_TEXT_X, y );
            text->textVPosDelta = MIS_BRIEF_OBJECTIVE_V_DELTA;
            text->extent.x = panel->extent.x - MIS_BRIEF_DROP_TEXT_X;
            text->m_focusEntry = true;
            text->active = false;
            text->message = IDSPB_DROP_POINT_TXT;
            text->m_entryKey = i;
            text->setFont( IDFNT_LUCIDA_9_2 );
            text->setText( gSsMissionDropPoints[ i ]->desc );
            text->extent.y = text->getMinYExtent();
            y += text->getMinYExtent();
         }
         panel->extent.y = y;
         pane->extent.y += y;
         pane->resize( pane->position, pane->extent );
      }
      else
         setSelectedDropPoint( 0 );
   }
}

// Shows the briefing page: the mission's media (a Smacker movie, or a bitmap with an optional voice file) is "name[,voice]".
//@WRITTEN 0x004ffd38 SimGui::GuiMisBriefController::showMissionBriefing
void GuiMisBriefController::showMissionBriefing()
{
   setShellMusicMode( true );
   Control *page = findControlWithTag( IDSPB_BRIEFING_SC_VIEW );
   if( page )
      page->setVisible( true );
   page = findControlWithTag( IDSPB_OBJ_LIST_SC_VIEW );
   if( page )
      page->setVisible( false );
   SimGui::SmackerCtrl *movie = (SimGui::SmackerCtrl *) findControlWithTag( IDSPB_SMK_VIEW );
   movie->setVisible( false );
   movie->close();
   GuiBitmapCtrl *picture = (GuiBitmapCtrl *) findControlWithTag( IDSPB_BMP_VIEW );
   picture->setVisible( false );

   const char *media = ( gSsCurrentMissionBrief && gSsCurrentMissionBrief->media ) ? gSsCurrentMissionBrief->media : "";
   char name[ MIS_BRIEF_MEDIA_BUFFER_SIZE ] = "";
   char voice[ MIS_BRIEF_MEDIA_BUFFER_SIZE ] = "";
   sscanf( media, "%[^,],%s", name, voice );
   if( name[ 0 ] )
   {
      int length = strlen( name );
      if( length > 4 )
      {
         if( stricmp( name + length - 4, ".smk" ) == 0 )
         {
            movie->setVisible( true );
            movie->setMovieDoneTag( IDSPB_SMK_VIEW );
            movie->open( name );
         }
         else
         {
            picture->setVisible( true );
            picture->load( name );
            if( voice[ 0 ] )
            {
               m_voiceHandle = Sfx::Manager::Play( manager, voice );
            }
         }
      }
   }
}

// Moves to the objectives page: the music and the movie stop, and the first objective is selected, which shows its picture.
//@WRITTEN 0x004ffec8 SimGui::GuiMisBriefController::showObjectives
void GuiMisBriefController::showObjectives()
{
   setShellMusicMode( false );
   Control *control = findControlWithTag( IDSPB_BRIEFING_SC_VIEW );
   control->setVisible( false );
   control = findControlWithTag( IDSPB_OBJ_LIST_SC_VIEW );
   control->setVisible( true );
   SimGui::SmackerCtrl *movie = (SimGui::SmackerCtrl *) findControlWithTag( IDSPB_SMK_VIEW );
   movie->setVisible( false );
   movie->close();
   Sfx::Manager::Stop( manager, m_voiceHandle );
   m_voiceHandle = 0;
   control = findControlWithTag( IDSPB_OBJ_ACTIVE_ARRAY );
   for( SimSet::iterator it = control->begin(); it < control->end(); it++ )
   {
      GuiTextWrap *objective = dynamic_cast<GuiTextWrap *>( *it );
      if( objective )
      {
         objective->onAction();
         root->makeFirstResponder( objective );
         return;
      }
   }
}

// Shows the picture of the objective a text stands for: a positive key counts the primary list, a negative one the secondary list.
//@WRITTEN 0x004fffcc SimGui::GuiMisBriefController::showObjectiveImage
void GuiMisBriefController::showObjectiveImage( Int32 index )
{
   GuiBitmapCtrl *picture = (GuiBitmapCtrl *) findControlWithTag( IDSPB_BMP_VIEW );
   picture->setVisible( false );
   const char *name;
   if( index > 0 )
      name = gSsPrimaryObjectives[ index - 1 ]->bmpName;
   else
      name = gSsSecondaryObjectives[ -index - 1 ]->bmpName;
   if( name && *name )
   {
      picture->load( name );
      picture->setVisible( true );
   }
}

// The messages of the two pages' buttons and of the movie.  The Responder base answers 0x186b8; the result is the message in every case.
//@WRITTEN 0x0050002c SimGui::GuiMisBriefController::onMessage
DWORD GuiMisBriefController::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSPB_SMK_VIEW:
         setShellMusicMode( false );
         break;
      case IDSTR_MISSION_BRIEFING:
         showMissionBriefing();
         break;
      case IDSTR_MISSION_OBJECTIVES:
         showObjectives();
         break;
      case IDSPB_OBJ_ACTIVE_ARRAY:
      {
         GuiTextWrap *objective = dynamic_cast<GuiTextWrap *>( sender );
         showObjectiveImage( objective->m_entryKey );
         break;
      }
      case IDSPB_DROP_POINT_BTN:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         setSelectedDropPoint( button->m_chatEntryClientId );
         break;
      }
      case IDSPB_DROP_POINT_TXT:
      {
         GuiTextWrap *entry = dynamic_cast<GuiTextWrap *>( sender );
         focusDropPointEntry( entry->m_entryKey );
         break;
      }
      case IDGUI_OMNIWEB:
         Parent::onMessage( sender, msg );
         break;
   }
   return msg;
}

// Publishes the chosen drop point to the script layer.
//@WRITTEN 0x00500134 SimGui::GuiMisBriefController::setSelectedDropPoint
void GuiMisBriefController::setSelectedDropPoint( Int32 index )
{
   if( gSsMissionDropPoints.size() == 0 )
   {
      Console->setVariable( "$Client::DropPointName", "" );
      return;
   }
   const char *name = gSsMissionDropPoints[ index ]->name;
   Console->setIntVariable( "$Client::DropPoint", index );
   Console->setVariable( "$Client::DropPointName", name ? name : "" );
}

// Selects the drop point button whose index is `index`.
//@WRITTEN 0x00500194 SimGui::GuiMisBriefController::focusDropPointEntry
void GuiMisBriefController::focusDropPointEntry( Int32 index )
{
   if( gSsMissionDropPoints.size() > 1 )
   {
      Control *panel = findControlWithTag( IDSPB_DROP_POINT_LIST );
      for( SimSet::iterator it = panel->begin(); it < panel->end(); it++ )
      {
         GuiButton *button = dynamic_cast<GuiButton *>( *it );
         if( button && button->m_chatEntryClientId == index )
         {
            button->onAction();
            root->makeFirstResponder( button );
            return;
         }
      }
   }
}

// Ten zero words, then Control's.
//@WRITTEN 0x00500224 SimGui::GuiMisBriefController::write
Persistent::Base::Error GuiMisBriefController::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   return Parent::write( sio, version, user );
}

// Ten words the original read discards, then Control's.
//@WRITTEN 0x00500308 SimGui::GuiMisBriefController::read
Persistent::Base::Error GuiMisBriefController::read( StreamIO &sio, int version, int user )
{
   Int32 unused;
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   return Parent::read( sio, version, user );
}

// The 'GCmb' tag is registered at the end of simGuiPersTags.cpp.

}
