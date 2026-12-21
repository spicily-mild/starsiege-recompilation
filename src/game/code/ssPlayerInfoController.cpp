#include <grdFile.h>
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <ssPlayerRep.h>
#include <ssVehicleClass.h>
#include <guiTextEdit.h>
#include <ssTeamRelation.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

#include <ssTeamBalance.h>
#include <FearPlayerPSC.h>

static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

namespace SimGui
{

//@WRITTEN 0x004f02c8 GuiPlayerInfoController::GuiPlayerInfoController
GuiPlayerInfoController::GuiPlayerInfoController()
 : m_changed( false ), m_changePending( false ), m_deferRefresh( true )
{
}

// The original onAdd is Control's and nothing else.
//@ 0x004f02f8
bool GuiPlayerInfoController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   return true;
}

// Control's, after the preferences are written out.
//@ 0x004f0310
void GuiPlayerInfoController::onRemove()
{
   exportClientPrefs();
   Parent::onRemove();
}

// The team list and the saved preferences fill the fields, then the local player's record, then the controller sends itself the
// refresh message 0x226cc (the same one the name and squad edits answer).
//@ 0x004f0324
void GuiPlayerInfoController::onWake()
{
   populateTeamList();
   loadClientPrefs();
   populateEntryFlagsList( manager->getId() );
   onMessage( 0, IDPIC_PLAYER_INPUT_CFG );
}

// The $client:: variables go to playerPrefs.cs, except while a recording plays back.  (Name invented.)
//@ 0x004f0358
void GuiPlayerInfoController::exportClientPrefs()
{
   PlayerPacketStreamClient *psc = static_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
   if( psc && !psc->ssIsServer() && psc->getOwner()->getStreamMode() == Net::PacketStream::PlaybackMode )
      return;
   Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false, NULL, 0 );
}

//@ 0x004f0394
void GuiPlayerInfoController::saveClientIdentity()
{
   char text[ 256 ];
   Control *content = root->getContentControl();
   GuiTextList *teams = static_cast<GuiComboBox *>( content->findControlWithTag( IDPIC_PLAYER_TEAM ) )->getContentTextList();
   Console->setIntVariable( "$client::Team", tagStringToMask( teams->getSelectedText(), manager ) );
   static_cast<TextEdit *>( content->findControlWithTag( IDPIC_PLAYER_NAME ) )->getText( text );
   Console->setVariable( "$client::Name", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDPIC_PLAYER_SQUADNAME ) )->getText( text );
   Console->setVariable( "$client::SquadName", text );
}

// The team combo takes the teams the server allows (all four with teams off), in the order yellow, blue, red, purple.  (Name invented.)
//@ 0x004f0434
void GuiPlayerInfoController::populateTeamList()
{
   GuiComboBox *combo = static_cast<GuiComboBox *>( root->getContentControl()->findControlWithTag( IDPIC_PLAYER_TEAM ) );
   combo->active = gServerSettings.teamsEnabled;
   GuiTextList *teams = combo->getContentTextList();
   teams->clearEntries();
   UInt8 allowed;
   if( !gServerSettings.teamsEnabled )
      allowed = 0x0f;
   else
      allowed = gServerSettings.allowedTeamMask;
   if( allowed & 0x1 )
      teams->addEntryBack( SimTagDictionary::getString( manager, IDSTR_TEAM_YELLOW ) );
   if( allowed & 0x2 )
      teams->addEntryBack( SimTagDictionary::getString( manager, IDSTR_TEAM_BLUE ) );
   if( allowed & 0x4 )
      teams->addEntryBack( SimTagDictionary::getString( manager, IDSTR_TEAM_RED ) );
   if( allowed & 0x8 )
      teams->addEntryBack( SimTagDictionary::getString( manager, IDSTR_TEAM_PURPLE ) );
   teams->setSelectedIndex( 0 );
   combo->updateTextFromListSelection();
}

// The preferences script is reloaded, then the team, name and squad fields take the $client:: variables (an empty name or squad shows
// "unknown" and marks the record changed).  (Name invented.)
//@ 0x004f0504
void GuiPlayerInfoController::loadClientPrefs()
{
   Control *content = root->getContentControl();
   Console->evaluate( "purgeResources();", false, NULL, 0 );
   Console->evaluate( "loadPlayerPref();", false, NULL, 0 );
   GuiComboBox *combo = static_cast<GuiComboBox *>( content->findControlWithTag( IDPIC_PLAYER_TEAM ) );
   GuiTextList *teams = combo->getContentTextList();
   Int32 team = Console->getIntVariable( "$client::Team" );
   if( team & 0xf )
   {
      teams->setSelectedIndex( bitMaskToIndex( team ) );
      combo->updateTextFromListSelection();
   }
   GuiTextEdit *field = static_cast<GuiTextEdit *>( content->findControlWithTag( IDPIC_PLAYER_NAME ) );
   field->m_focusLostMessage = IDPIC_PLAYER_NAME;
   const char *value = Console->getVariable( "$client::Name" );
   if( value && *value )
      field->setText( value );
   else
   {
      field->setText( SimTagDictionary::getString( manager, IDSTR_UNKNOWN ) );
      m_changed = true;
   }
   field = static_cast<GuiTextEdit *>( content->findControlWithTag( IDPIC_PLAYER_SQUADNAME ) );
   field->m_focusLostMessage = IDPIC_PLAYER_SQUADNAME;
   value = Console->getVariable( "$client::SquadName" );
   if( value && *value )
      field->setText( value );
   else
   {
      field->setText( SimTagDictionary::getString( manager, IDSTR_UNKNOWN ) );
      m_changed = true;
   }
}

// An edit of the name or squad marks the record changed.  A team change while the local player's vehicle is alive in the game first asks
// for confirmation, since the vehicle is given up.
//@ 0x004f0654
DWORD GuiPlayerInfoController::onMessage( SimObject *, DWORD msg )
{
   Control *content = root->getContentControl();   // unused, as in the original
   saveClientIdentity();
   switch( msg )
   {
      case IDPIC_PLAYER_NAME:
      case IDPIC_PLAYER_SQUADNAME:
         m_changed = true;
         break;
      case IDPIC_PLAYER_TEAM:
      {
         Vehicle *vehicle = findLocalPlayerVehicle( manager );
         if( !vehicle || vehicle->destructionState || vehicle->previewMode )
            m_changed = true;
         else
         {
            m_deferRefresh = true;
            Console->setVariable( "Dlg::Confirm", "Your vehicle is currently active in the game.  By changing teams, you will be sacrificing your current vehicle and giving the last person to hit you a credit for the kill.\n\n  Do you wish to continue?" );
            root->onMessage( 0, IDDLG_CONFIRM );
         }
         break;
      }
   }
   return msg;
}

// While m_deferRefresh is set, a refresh is either deferred (m_changed records it) or applied now to the local player's record.
//@WRITTEN 0x004f06e8 GuiPlayerInfoController::refreshOrDefer
void GuiPlayerInfoController::refreshOrDefer( bool defer )
{
   if( m_deferRefresh )
   {
      if( defer )
         m_changed = true;
      else
         populateEntryFlagsList( manager->getId() );
      m_deferRefresh = false;
   }
}

// Nothing is done before a render.
//@ 0x004f0718
void GuiPlayerInfoController::onPreRender()
{
}

// The identity the player panel sends the server: the fields are saved to the $client:: variables, which are then read
// back: the team, the name and the squad (each "no name" when unset), cut to 0x16 characters.
//@WRITTEN 0x004f071c GuiPlayerInfoController::fillIdentity
void GuiPlayerInfoController::fillIdentity( Identity *dest )
{
   saveClientIdentity();
   dest->team = Console->getIntVariable( "$client::Team", 0 );
   const char *name = Console->getVariable( "$client::Name" );
   strncpy( dest->name, name ? name : "no name", sizeof( dest->name ) - 1 );
   dest->name[ sizeof( dest->name ) - 1 ] = 0;
   const char *squad = Console->getVariable( "$client::SquadName" );
   strncpy( dest->squad, squad ? squad : "no name", sizeof( dest->squad ) - 1 );
   dest->squad[ sizeof( dest->squad ) - 1 ] = 0;
}

//@ 0x004f0790
void GuiPlayerInfoController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
}

//@ 0x004f0798
void GuiPlayerInfoController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
}

// The name edit's text with its leading blanks skipped: the "no name" complaint when nothing is left, else NULL.  The wait room's JOIN
// arm asks it first.  (Name invented.)
//@ 0x004f07a0
const char *GuiPlayerInfoController::nameComplaint()
{
   char text[ 84 ];
   static_cast<TextEdit *>( root->getContentControl()->findControlWithTag( IDPIC_PLAYER_NAME ) )->getText( text );
   const char *p = text;
   while( *p && isspace( *p ) )
      p++;
   if( !*p )
      return SimTagDictionary::getString( manager, IDSTR_INVALID_PLAYER_NAME );
   return 0;
}

//@WRITTEN 0x004f07f8 GuiPlayerInfoController::setDependentControlsEnabled
void GuiPlayerInfoController::setDependentControlsEnabled( bool disabled )
{
   ActiveCtrl *c = (ActiveCtrl *) findControlWithTag( IDPIC_PLAYER_TEAM );
   c->active = !disabled;
   if( !disabled && !gServerSettings.teamsEnabled )
      c->active = false;
   c->setUpdate();
   c = (ActiveCtrl *) findControlWithTag( IDPIC_PLAYER_NAME );
   c->active = !disabled;
   c->setUpdate();
   c = (ActiveCtrl *) findControlWithTag( IDPIC_PLAYER_SQUADNAME );
   c->active = !disabled;
   c->setUpdate();
}

// When the record is the local player's: the name and squad fields take its name and squad (unless that field has the
// focus), and the team combo selects the player's team.
//@WRITTEN 0x004f0890 GuiPlayerInfoController::populateEntryFlagsList
void GuiPlayerInfoController::populateEntryFlagsList( SimObjectId clientId )
{
   if( clientId != manager->getId() )
      return;
   PlayerManager *pm = getPlayerManager( manager );
   if( !pm )
      return;
   PlayerRep *rep = pm->findEntryById( clientId );
   if( !rep )
      return;

   Control *field = findControlWithTag( IDPIC_PLAYER_NAME );
   if( field != root->getFirstResponder() )
   {
      static_cast<SimpleText *>( field )->setText( rep->name );
      field->setUpdate();
   }
   field = findControlWithTag( IDPIC_PLAYER_SQUADNAME );
   if( field != root->getFirstResponder() )
   {
      static_cast<SimpleText *>( field )->setText( rep->squad );
      field->setUpdate();
   }

   GuiComboBox *combo = static_cast<GuiComboBox *>( root->getContentControl()->findControlWithTag( IDPIC_PLAYER_TEAM ) );
   if( combo->active )
   {
      GuiTextList *teams = combo->getContentTextList();
      // Stable build (memstar TeamSelectionCrashFix, 1.004 0x693f1c = the runtime stricmp 1.003 0x684024, null argument): a neutral
      // team (mask 0) has no display string, maskToTagString gives 0 and findEntry handed it to stricmp.
      const char *teamText = maskToTagString( rep->team, manager );
      Int32 index = teamText ? teams->findEntry( teamText ) : -1;
#line 289
      if( index >= 0 )
         teams->setSelectedIndex( index );
      combo->updateTextFromListSelection();
   }
}

}  // namespace SimGui
