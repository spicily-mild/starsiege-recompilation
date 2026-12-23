// GuiServerInfoController; GuiServerInfoList is the next module (ssServerInfoList.cpp).
#include <grdFile.h>
#include <ssServerSettings.h>
#include <ssGuiSummaryControls.h>
#include <ssPlayerRep.h>
#include <simGame.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}


namespace SimGui
{

//@ 0x004fca18
GuiServerInfoController::GuiServerInfoController()
{
   m_scrollList = 0;
   m_list = 0;
}

//@WRITTEN 0x004fca44 GuiServerInfoController::onWake
void GuiServerInfoController::onWake()
{
   if( !Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
   {
      m_scrollList = new GuiFancyScrollList;
      m_scrollList->position.set( 6, 0x65 );
      m_scrollList->extent.set( 0x210, 0xbb );
      manager->addObject( m_scrollList );
      addObject( m_scrollList );
      m_list = new GuiServerInfoList;
      manager->addObject( m_list );
      m_list->onWake();
      m_scrollList->replaceChildObject( m_list );
      m_scrollList->resize( m_scrollList->position, m_scrollList->extent );

      SimpleText *text = dynamic_cast<SimpleText *>( findControlWithTag( IDSIC_MISSION ) );
      if( text )
         text->setText( gServerSettings.serverName );
      text = dynamic_cast<SimpleText *>( findControlWithTag( IDSIC_GAME_TYPE ) );
      if( text )
         text->setText( SimTagDictionary::getString( manager, gServerSettings.teamsEnabled ? IDSTR_TEAM_PLAY : IDSTR_DEATH_MATCH ) );
      text = dynamic_cast<SimpleText *>( findControlWithTag( IDSIC_ALLOW_DROP ) );
      if( text )
         text->setText( SimTagDictionary::getString( manager, gServerSettings.dropInAllowed ? IDSTR_YES : IDSTR_NO ) );

      GuiStatusDisp *stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_MAX_TECH_LEVEL ) );
      if( stat )
         stat->setStatBarValueImmediate( 0, gServerSettings.maxTechLevel );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_FRAG_LIMIT ) );
      if( stat )
         stat->setStatBarValueImmediate( 0, gServerSettings.fragLimit );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_SPAWN_LIMIT ) );
      if( stat )
         stat->setStatBarValueImmediate( 0, gServerSettings.spawnLimit );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_TIME_LIMIT ) );
      if( stat )
         stat->setStatBarValueImmediate( 0, gServerSettings.missionMinutes );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_MAX_COMBAT_VALUE_PER_PLAYER ) );
      if( stat )
         stat->setStatBarValue( 0, gServerSettings.maxCombatValue );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_MAX_MASS_PER_PLAYER ) );
      if( stat )
         stat->setStatBarValue( 0, gServerSettings.maxMass );
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_MAX_MASS_PER_TEAM ) );
      if( stat )
      {
         stat->setVisible( gServerSettings.teamsEnabled );
         stat->setStatBarValue( 0, gServerSettings.teamMassCap );
      }
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_MAX_COMBAT_VALUE_PER_TEAM ) );
      if( stat )
      {
         stat->setVisible( gServerSettings.teamsEnabled );
         stat->setStatBarValue( 0, gServerSettings.teamCombatCap );
      }
      stat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_NUM_PLAYERS ) );
      if( stat )
      {
         stat->setStatBarValueImmediate( 1, gServerSettings.maxPlayers );
         PlayerManager *pm = getPlayerManager( manager );
         if( pm )
         {
            const Vector<PlayerRep *> *reps = &pm->playerReps;
            stat->setStatBarValueImmediate( 0, reps->size() );
         }
      }
   }
}

// A player was added: the list takes the row, and the summary bar is set to the player count.
//@WRITTEN 0x004fcef4 GuiServerInfoController::refreshPlayerPanelOnAdd
void GuiServerInfoController::refreshPlayerPanelOnAdd( Int32 clientId )
{
   if( m_list )
      m_list->refreshEntryList( clientId );

   GuiStatusDisp *bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_NUM_PLAYERS ) );
   if( bar )
   {
      PlayerManager *pm = getPlayerManager( manager );
      if( pm )
      {
         Vector<PlayerRep *> &reps = pm->playerReps;
         bar->setStatBarValueImmediate( 0, reps.size() );
      }
   }
}

// A player was removed: the list drops the row, and the summary bar is set to the player count.
//@WRITTEN 0x004fcf88 GuiServerInfoController::refreshPlayerPanelOnRemove
void GuiServerInfoController::refreshPlayerPanelOnRemove( Int32 clientId )
{
   if( m_list )
      m_list->removePlayerRowById( clientId );

   GuiStatusDisp *bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSIC_NUM_PLAYERS ) );
   if( bar )
   {
      PlayerManager *pm = getPlayerManager( manager );
      if( pm )
      {
         Vector<PlayerRep *> &reps = pm->playerReps;
         bar->setStatBarValueImmediate( 0, reps.size() );
      }
   }
}

//@WRITTEN 0x004fd01c GuiServerInfoController::refreshEmbeddedPlayerList
void GuiServerInfoController::refreshEmbeddedPlayerList( Int32 clientId )
{
   if( m_list )
      m_list->refreshFromPlayerSubsystem( clientId );
}

// The panel forwards the client id only when its embedded row list exists.
//@WRITTEN 0x004fd030 GuiServerInfoController::loadVehicleDefIntoPanelIfPresent
void GuiServerInfoController::loadVehicleDefIntoPanelIfPresent( Int32 clientId )
{
   if( m_list )
      m_list->loadScreenVehicleDefinition( clientId );
}

// The server-info field shows the server name;
// a missing control or one of another class is ignored.
//@WRITTEN 0x004fd044 GuiServerInfoController::clearServerInfoText
void GuiServerInfoController::clearServerInfoText()
{
   SimpleText *field = dynamic_cast<SimpleText *>( findControlWithTag( IDSIC_MISSION ) );
   if( field )
      field->setText( gServerSettings.serverName );
}

}  // namespace SimGui
