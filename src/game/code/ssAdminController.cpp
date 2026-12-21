#include <grdFile.h>
#include <guiButton.h>
#include <ssGuiSummaryControls.h>
#include <ssPlayerRep.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

#define ADMIN_MSG_KICK           IDSTR_KICK      // the Kick button
#define ADMIN_MSG_BAN            IDSTR_BAN      // the Ban button
namespace SimGui
{

//@WRITTEN 0x00508b80 GuiAdminPlayerList::GuiAdminPlayerList
GuiAdminPlayerList::GuiAdminPlayerList()
{
   noDuplicates = false;
}

// On waking, every player but the local one is listed.
//@ 0x00508ba4
void GuiAdminPlayerList::onWake()
{
   Parent::onWake();
   PlayerManager *pm = getPlayerManager( manager );
   if( pm )
   {
      Vector<PlayerRep *> &reps = pm->playerReps;
      for( int i = 0; i < reps.size(); i++ )
      {
         if( reps[ i ]->id != manager->getId() )
            addChatSourceToListIfMissing( reps[ i ]->id );
      }
   }
}

// A player not in the list is added by name, keyed by the client id, and the list re-sorted with the selection kept.
// The manager's PlayerManager is not null-tested (a world without one faults here, as in the original game).
//@WRITTEN 0x00508c18 GuiAdminPlayerList::addChatSourceToListIfMissing
void GuiAdminPlayerList::addChatSourceToListIfMissing( Int32 clientId )
{
   if( findChatRowByDataWord( clientId ) == NULL )
   {
      PlayerManager *pm = getPlayerManager( manager );
      PlayerRep *rep = pm->findEntryById( clientId );
      addEntryFront( rep->name );
      entries[ 0 ].data = (void *) clientId;

      Int32 selectedData;
      bool hadSelection = getSelectedRowDataWord( &selectedData );
      sortListEntries();
      if( hadSelection )
         selectRowByDataWord( selectedData );
   }
}

// The selected row's data word through *dataWord; false when nothing is selected.
//@WRITTEN 0x00508ca8 GuiAdminPlayerList::getSelectedRowDataWord
bool GuiAdminPlayerList::getSelectedRowDataWord( Int32 *dataWord )
{
   if( selected == -1 )
      return false;
   *dataWord = (Int32) entries[ selected ].data;
   return true;
}

// Selects the row carrying the data word; -1 (nothing) when none does.
//@WRITTEN 0x00508cc8 GuiAdminPlayerList::selectRowByDataWord
void GuiAdminPlayerList::selectRowByDataWord( Int32 dataWord )
{
   for( int i = 0; i < entries.size(); i++ )
   {
      if( (Int32) entries[ i ].data == dataWord )
      {
         setSelectedIndex( i );
         return;
      }
   }
   setSelectedIndex( -1 );
}

// Swaps the matching row with the first and drops the first.  (The swap is whole-row; the departing player's name goes
// with it.)
//@WRITTEN 0x00508d00 GuiAdminPlayerList::removeRowBySwapWithFront
void GuiAdminPlayerList::removeRowBySwapWithFront( Int32 dataWord )
{
   if( entries.size() == 0 )
      return;

   Entry *row = findChatRowByDataWord( dataWord );
   if( row == NULL )
      return;

   Entry saved = *row;
   *row = entries[ 0 ];
   entries[ 0 ] = saved;
   removeEntryFront();
}

// The player's row is dropped and added again (the list order follows the name), the selection kept.
//@WRITTEN 0x00508d6c GuiAdminPlayerList::refreshChatSourceListPreservingSelection
void GuiAdminPlayerList::refreshChatSourceListPreservingSelection( Int32 clientId )
{
   Int32 selectedData;
   bool hadSelection = getSelectedRowDataWord( &selectedData );
   removeRowBySwapWithFront( clientId );
   addChatSourceToListIfMissing( clientId );
   if( hadSelection )
      selectRowByDataWord( selectedData );
}

// The row whose data word is the client id; NULL for none.
//@WRITTEN 0x00508da4 GuiAdminPlayerList::findChatRowByDataWord
GuiTextList::Entry *GuiAdminPlayerList::findChatRowByDataWord( Int32 dataWord )
{
   for( int i = 0; i < entries.size(); i++ )
   {
      if( (Int32) entries[ i ].data == dataWord )
         return &entries[ i ];
   }
   return NULL;
}

//@WRITTEN 0x00508dd8 GuiAdminController::GuiAdminController
GuiAdminController::GuiAdminController()
 : m_list( 0 )
{
}

// Kick and Ban are enabled while the player list has a selected row.  A button is touched (and redrawn) only when its
// state changes.
//@WRITTEN 0x00508dfc GuiAdminController::updateKickBanButtons
void GuiAdminController::updateKickBanButtons()
{
   bool enable = m_list && m_list->getSelectedIndex() >= 0;

   GuiButton *kick = dynamic_cast<GuiButton *>( findControlWithTag( ADMIN_MSG_KICK ) );
   if( enable != kick->active )
   {
      kick->active = enable;
      kick->setUpdate();
   }
   GuiButton *ban = dynamic_cast<GuiButton *>( findControlWithTag( ADMIN_MSG_BAN ) );
   if( enable != ban->active )
   {
      ban->active = enable;
      ban->setUpdate();
   }
}

//@WRITTEN 0x00508eac GuiAdminController::onPreRender
void GuiAdminController::onPreRender()
{
   updateKickBanButtons();
}

//@ 0x00508eb4
void GuiAdminController::onWake()
{
   m_list = dynamic_cast<GuiAdminPlayerList *>( findControlWithTag( IDADM_PLAYER_LIST ) );
}

// Kick and Ban name the selected player to the console and open the reason dialog.
//@ 0x00508ef0
DWORD GuiAdminController::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case ADMIN_MSG_KICK:
      case ADMIN_MSG_BAN:
      {
         Int32 playerId;
         if( m_list->getSelectedRowDataWord( &playerId ) )
         {
            Console->setIntVariable( "$Gui::PlayerIdToKickBan", playerId );
            Console->setVariable( "$Gui::PlayerNameToKickBan", m_list->getSelectedText() );
            Console->setBoolVariable( "$Gui::Kick", msg == ADMIN_MSG_KICK );
            root->onMessage( 0, IDDLG_KICK_BAN_CONFIRM );
            return 0;
         }
         return 0;
      }
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x00508f8c GuiAdminController::addChatSourceUnlessLocalPlayer
void GuiAdminController::addChatSourceUnlessLocalPlayer( SimObjectId clientId )
{
   GuiAdminPlayerList *list;
   if( clientId != manager->getId() && ( list = m_list ) != 0 )
      list->addChatSourceToListIfMissing( clientId );
}

// Removes by swap-with-front: it drops the named player's row.
//@WRITTEN 0x00508fa8 GuiAdminController::removeChatSourceUnlessLocalPlayer
void GuiAdminController::removeChatSourceUnlessLocalPlayer( SimObjectId clientId )
{
   GuiAdminPlayerList *list;
   if( clientId != manager->getId() && ( list = m_list ) != 0 )
      list->removeRowBySwapWithFront( clientId );
}

//@WRITTEN 0x00508fc4 GuiAdminController::updateListForNonLocalPlayer
void GuiAdminController::updateListForNonLocalPlayer( SimObjectId clientId )
{
   GuiAdminPlayerList *list;
   if( clientId != manager->getId() && ( list = m_list ) != 0 )
      list->refreshChatSourceListPreservingSelection( clientId );
}

}  // namespace SimGui
