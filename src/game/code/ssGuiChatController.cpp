//----------------------------------------------------------------------------------------------
// ssGuiChatController.cpp -- SimGui::GuiChatController's constructor, the wait room's player list.
// The other members are written in engine/SimGui/code/simGuiPersTags.cpp; the tag is registered in
// ssShellControls.cpp.  The constructor was in FearGuiChat.cpp, the Tribes chat edit's unit, until that unit was deleted.
//----------------------------------------------------------------------------------------------
#include <grdFile.h>
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssChatFlood.h> // the three chat posters follow the series
#include <ssShellControls.h>
#include "guiButton.h"
#include "ssGuiIRCDialogs.h"

#include <ssPlayerRep.h>
#include <ssActionCoordinator.h>
#include <ssTeamBalance.h>
#include <ssTeamRelation.h>
#include <ssScoring.h>

// The original controls look the PlayerManager up the same way everywhere: `manager->findObject( 0x273 )`, then a __DynamicCast from SimObject
// (descriptor) to PlayerManager, with the manager copied into a callee-saved register first.  That copy is what an inline
// Function taking the manager compiles to (a local variable does the same; the plain expression `manager->findObject(...)` does not), so the sites
// call this.  The tree's PlayerManager::get (PlayerManager.h) is the Tribes C cast, which the original callers do not use; it is left alone because
// ~50 objects include that header.  (Also defined, identically, in simGuiPersTags.cpp / ssShellControls.cpp.)
static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

namespace SimGui
{

// The wait room's message tags and the chat line's key codes (GuiTextEdit::m_lastKeyDown is a DirectInput scan code).
enum
{
   WR_TAG_PLAYER_LIST   = IDCSD_DEST_ARRAY,    // the list's grid, and the message every entry button sends
   WR_TAG_CHAT_INPUT    = IDSTR_EDIT,    // the typed chat line
   WR_TAG_ALL_PLAYERS   = IDSTR_CHAT_ARRAY_ALL,    // the "everyone" entry's caption
   WR_TAG_TEAM_CAPTION  = IDSTR_CHAT_ARRAY_YELLOW,    // the first of the four team entries' captions
   WR_TAG_NO_RECIPIENT  = IDSTR_CHAT_DESTINATION,    // the Dlg::Error text when nobody is checked
   WR_MSG_CLOSE_DIALOG  = IDDLG_ERROR,
   WR_ENTRY_ALL         = 4,          // button id of the "everyone" entry; 0..3 are the teams, larger ids are players
   WR_ENTRY_CELL_WIDTH  = 255,
   WR_ENTRY_CELL_HEIGHT = 15,
   WR_ENTRY_EXTENT_X    = 250
};

enum
{
   WR_BUTTON_MODE_ENTRY = 4,
   WR_KEY_ESCAPE        = 0x01,
   WR_KEY_RETURN        = 0x1c,
   WR_KEY_SPACE         = 0x39        // stored back so the same key is not handled twice
};

}  // namespace SimGui

namespace SimGui
{
//@WRITTEN 0x004f7af0 GuiChatController::GuiChatController
GuiChatController::GuiChatController()
 : m_buttons( 0 )
{
}

}

namespace SimGui
{
// Slot 13.
//@WRITTEN 0x004f7b14 SimGui::GuiChatController::onAdd
bool GuiChatController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   return true;
}

}

namespace SimGui
{
// Slot 14.
//@WRITTEN 0x004f7b2c SimGui::GuiChatController::onRemove
void GuiChatController::onRemove()
{
   Parent::onRemove();
}

}

namespace SimGui
{
// The grid forgets itself when it is the child removed.
//@WRITTEN 0x004f7b34 SimGui::GuiChatController::removeObject
void GuiChatController::removeObject( SimObject *object )
{
   if( object == m_buttons )
      m_buttons = 0;
   Parent::removeObject( object );
}

}

namespace SimGui
{
// Slot 18.
//@WRITTEN 0x004f7b4c SimGui::GuiChatController::onDeleteNotify
void GuiChatController::onDeleteNotify( SimObject *object )
{
   if( object == m_buttons )
      m_buttons = 0;
   Parent::onDeleteNotify( object );
}

}

namespace SimGui
{
// A remote player joined: a button carrying the player's name, 250 wide, sending message 0x22922, is created and added to
// the manager and to the list's container -- unless the console says not to, the player is the local one, or a button for the id exists.
//@WRITTEN 0x004f7b64 GuiChatController::createEntryButton
void GuiChatController::createEntryButton( SimObjectId clientId )
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;
   if( clientId == manager->getId() )
      return;
   if( m_buttons == 0 )
      return;
   PlayerManager *pm = getPlayerManager( manager );
   if( pm == 0 )
      return;
   PlayerRep *rep = pm->findEntryById( clientId );
   if( rep == 0 )
      return;

   GuiButton *button;                                                                           // one variable: the loop's element and the new button share it
   for( SimObject **p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      button = (GuiButton *) *p;
      if( button->m_chatEntryClientId == clientId )
         return;
   }

   button = new GuiButton;
   manager->addObject( button );
   m_buttons->addObject( button );
   button->applyControlStateAppearance( 4 );
   button->m_chatEntryClientId = clientId;
   button->setText( rep->name );
   button->extent.x = 250;
   button->message = IDCSD_DEST_ARRAY;
}

}

namespace SimGui
{
// A player left: the first button carrying the id is marked for deletion (not deleted: this may run inside the
// container's own iteration).
//@WRITTEN 0x004f7ca8 GuiChatController::markWaitRoomEntryForDelete
void GuiChatController::markWaitRoomEntryForDelete( Int32 clientId )
{
   if( m_buttons == 0 )
      return;
   for( SimObject **p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      GuiButton *button = (GuiButton *) *p;
      if( clientId == button->m_chatEntryClientId )
      {
         manager->deleteObject( button );
         return;
      }
   }
}

}

namespace SimGui
{
// A remote player's record changed: its button's text becomes the player's name.
//@WRITTEN 0x004f7cf0 GuiChatController::refreshPanelForRemotePlayer
void GuiChatController::refreshPanelForRemotePlayer( SimObjectId clientId )
{
   if( clientId == manager->getId() )
      return;
   if( m_buttons == 0 )
      return;
   PlayerManager *pm = getPlayerManager( manager );
   if( pm == 0 )
      return;
   PlayerRep *rep = pm->findEntryById( clientId );
   if( rep == 0 )
      return;

   for( SimObject **p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      GuiButton *button = (GuiButton *) *p;
      if( clientId == button->m_chatEntryClientId )
      {
         button->setText( rep->name );
         return;
      }
   }
}

}

namespace SimGui
{
// Unless the console says not to, finds the grid (tag 0x22922), sets its cells to 255 x 15 with no
// spacing, and files the entry buttons in it: "everyone" (id 4) in row 0, one per allowed team (ids 0..3) from row 1, then, appended
// to the grid unplaced, one per remote player.
//@WRITTEN 0x004f7d9c SimGui::GuiChatController::onWake
void GuiChatController::onWake()
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;

   m_buttons = dynamic_cast<GuiActiveArray *>( findControlWithTag( WR_TAG_PLAYER_LIST ) );
   if( m_buttons == 0 )
      return;

   m_buttons->cellSize = Point2I( WR_ENTRY_CELL_WIDTH, WR_ENTRY_CELL_HEIGHT );
   m_buttons->spacing = Point2I( 0, 0 );

   GuiButton *button = new GuiButton;
   manager->addObject( button );
   m_buttons->setGridCellObject( button, Point2I( 0, 0 ) );
   button->applyControlStateAppearance( WR_BUTTON_MODE_ENTRY );
   button->m_chatEntryClientId = WR_ENTRY_ALL;
   button->m_checked = true;
   button->setUpdate();
   button->setText( SimTagDictionary::getString( manager, WR_TAG_ALL_PLAYERS ) );
   button->message = WR_TAG_PLAYER_LIST;
   button->extent.x = WR_ENTRY_EXTENT_X;

   if( gServerSettings.teamsEnabled )
   {
      UInt8 allowed = !gServerSettings.teamsEnabled ? (UInt8) 0x0f : gServerSettings.allowedTeamMask;
      Int32 team = 0;
      Int32 tag = WR_TAG_TEAM_CAPTION;
      Int32 row = 1;
      for( Int32 i = 0; i < 4; i++, team++, tag++ )
      {
         if( teamMaskFromTreeIndex( i ) & allowed )
         {
            button = new GuiButton;
            manager->addObject( button );
            m_buttons->setGridCellObject( button, Point2I( 0, row++ ) );
            button->applyControlStateAppearance( WR_BUTTON_MODE_ENTRY );
            button->m_chatEntryClientId = team;
            button->setText( SimTagDictionary::getString( manager, tag ) );
            button->message = WR_TAG_PLAYER_LIST;
            button->extent.x = WR_ENTRY_EXTENT_X;
         }
      }
   }

   PlayerManager *pm = getPlayerManager( manager );
   if( pm == 0 )
      return;
   Vector<PlayerRep *> &reps = pm->playerReps;
   for( Int32 n = 0; n < reps.size(); n++ )
   {
      if( reps[ n ]->id == manager->getId() )
         continue;
      button = new GuiButton;
      manager->addObject( button );
      m_buttons->addObject( button );
      button->applyControlStateAppearance( WR_BUTTON_MODE_ENTRY );
      button->m_chatEntryClientId = reps[ n ]->id;
      button->setText( reps[ n ]->name );
      button->message = WR_TAG_PLAYER_LIST;
      button->extent.x = WR_ENTRY_EXTENT_X;
   }
}

}

namespace SimGui
{
// Slot 54 (the Responder's onKeyDown).  The chat line's last key: Return sends the trimmed text (double quotes
// become single) and clears the line when it was sent; Escape clears it.  Either stores the space code back; anything else goes on.
//@WRITTEN 0x004f80a0 SimGui::GuiChatController::onKeyDown
void GuiChatController::onKeyDown( const Event &event )
{
   char buf[ 256 ];
   GuiTextEdit *edit = (GuiTextEdit *) findControlWithTag( WR_TAG_CHAT_INPUT );
   if( edit )
   {
      switch( edit->m_lastKeyDown )
      {
         case WR_KEY_RETURN:
         {
            edit->getText( buf );
            char *text = buf;
            while( *text && isspace( *text ) )
               text++;
            if( *text )
            {
               for( char *q = text; *q; q++ )
                  if( *q == '"' )
                     *q = '\'';
               if( sendChatMessage( text ) )
                  edit->setText( "" );
               edit->m_lastKeyDown = WR_KEY_SPACE;
               return;
            }
            break;
         }
         case WR_KEY_ESCAPE:
            edit->setText( "" );
            edit->m_lastKeyDown = WR_KEY_SPACE;
            return;
      }
   }
   Parent::onKeyDown( event );
}

}

namespace SimGui
{
// The typed line goes to the checked entries: everyone (id 4) alone, else the checked teams as one mask plus the
// checked players whose team is not already in it; a team-only send ends with a copy to the sender.  Nobody checked raises Dlg::Error.
//@WRITTEN 0x004f8160 SimGui::GuiChatController::sendChatMessage
bool GuiChatController::sendChatMessage( const char *text )
{
   ActionCoordinator *coordinator = findHudObject( manager );
   if( coordinator && coordinator->checkChatFloodLimit() )
      return true;

   SimObject **p;
   GuiButton *entry;
   for( p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      entry = (GuiButton *) *p;
      if( entry->m_chatEntryClientId == WR_ENTRY_ALL && entry->m_checked )
      {
         ssPostChatMessage( manager, SS_CHAT_TO_ALL_TEAMS, 0, text, 0, 0.0f );
         return true;
      }
   }

   UInt8 teams = 0;
   bool sent = false;
   for( p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      entry = (GuiButton *) *p;
      if( entry->m_checked )
      {
         switch( entry->m_chatEntryClientId )
         {
            case WR_ENTRY_ALL:
               break;
            case TeamYellow:
               teams |= TeamMaskYellow;
               break;
            case TeamBlue:
               teams |= TeamMaskBlue;
               break;
            case TeamRed:
               teams |= TeamMaskRed;
               break;
            case TeamPurple:
               teams |= TeamMaskPurple;
               break;
         }
      }
   }
   if( teams )
   {
      ssPostChatMessage( manager, teams, 0, text, 0, 0.0f );
      sent = true;
   }

   for( p = m_buttons->begin(); p < m_buttons->end(); p++ )
   {
      entry = (GuiButton *) *p;
      if( entry->m_checked )
      {
         switch( (UInt32) entry->m_chatEntryClientId )
         {
            case TeamYellow:
            case TeamBlue:
            case TeamRed:
            case TeamPurple:
            case WR_ENTRY_ALL:
               break;
            default:
            {
               PlayerManager *pm = getPlayerManager( manager );
               if( pm )
               {
                  PlayerRep *rep = pm->findEntryById( entry->m_chatEntryClientId );
                  if( rep && !( rep->team & teams ) )
                  {
                     ssPostChatMessage( manager, entry->m_chatEntryClientId, 0, text, 0, 0.0f );
                     sent = true;
                  }
               }
            }
         }
      }
   }

   if( !teams && sent )
      ssPostChatMessage( manager, manager->getId(), 0, text, 0, 0.0f );
   if( !sent )
   {
      Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, WR_TAG_NO_RECIPIENT ) );
      root->onMessage( 0, WR_MSG_CLOSE_DIALOG );
      return false;
   }
   return true;
}

}

namespace SimGui
{
// The Responder's onMessage.  An entry button's message (0x22922) selects it: choosing "everyone"
// unchecks every other entry, choosing any other entry unchecks "everyone".
//@WRITTEN 0x004f83b0 SimGui::GuiChatController::onMessage
DWORD GuiChatController::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case WR_TAG_PLAYER_LIST:
      {
         GuiButton *chosen = dynamic_cast<GuiButton *>( sender );
         if( chosen )
         {
            bool all = chosen->m_chatEntryClientId == WR_ENTRY_ALL;
            for( SimObject **p = m_buttons->begin(); p < m_buttons->end(); p++ )
            {
               GuiButton *entry = (GuiButton *) *p;
               if( all )
               {
                  if( entry->m_chatEntryClientId != WR_ENTRY_ALL )
                  {
                     entry->m_checked = false;
                     entry->setUpdate();
                  }
               }
               else if( entry->m_chatEntryClientId == WR_ENTRY_ALL )
               {
                  entry->m_checked = false;
                  entry->setUpdate();
               }
            }
         }
         break;
      }
   }
   return Parent::onMessage( sender, msg );
}

}

namespace SimGui
{
// Slot 43.
//@WRITTEN 0x004f846c SimGui::GuiChatController::onPreRender
void GuiChatController::onPreRender()
{
}

}

namespace SimGui
{
// Slot 11.
//@WRITTEN 0x004f8470 SimGui::GuiChatController::inspectRead
void GuiChatController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
}

} // namespace SimGui

namespace SimGui
{
// Slot 12.
//@WRITTEN 0x004f8478 SimGui::GuiChatController::inspectWrite
void GuiChatController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
}
}
