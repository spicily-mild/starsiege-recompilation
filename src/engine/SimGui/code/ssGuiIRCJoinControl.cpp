//
// ssGuiIRCJoinControl.cpp -- the Join Channel dialog: SimGui::GuiIRCJoinControl.  The classes are declared in inc/ssGuiIRCDialogs.h; the list is in
// ssGuiIRCChannelList.cpp, the text edit in ssGuiActiveTextEdit.cpp, the ban and channel-properties dialogs in their own files.
//
#include "guiButton.h"
#include "ssGuiIRCDialogs.h"
#include "ircClient.h"
#include "ssCampaignDataBlockRegistry.h"

namespace SimGui
{


//=============================================================================================================================
// GuiIRCJoinControl
//=============================================================================================================================

// A Control with the two vtables; the client and the channel buffer are not cleared.
//@WRITTEN 0x004c44e8 SimGui::GuiIRCJoinControl::GuiIRCJoinControl
GuiIRCJoinControl::GuiIRCJoinControl()
{
}

//@WRITTEN 0x004c4504 SimGui::GuiIRCJoinControl::~GuiIRCJoinControl
GuiIRCJoinControl::~GuiIRCJoinControl()
{
}

// Finds the IRC client; unless $Gui::NoAutoCreate is set the name edit is told about the list and the list is filled.
//@WRITTEN 0x004c4538 SimGui::GuiIRCJoinControl::onWake
void GuiIRCJoinControl::onWake()
{
   m_client = IRCClient::find( manager );
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      GuiActiveTextEdit *edit = (GuiActiveTextEdit *) findControlWithTag( IDIRJ_EDT_CHANNEL );
      edit->associateList( (GuiIRCChannelFancyList *) findControlWithTag( IDIRJ_FLS_CHANNELS ) );
      populateChannelList();
   }
}

// The default channels go into the list (with the name and topic the IRC client knows when it has
// the channel); with none, the scroll wrapper turns the list inactive.
//@WRITTEN 0x004c4594 SimGui::GuiIRCJoinControl::populateChannelList
void GuiIRCJoinControl::populateChannelList()
{
   GuiIRCChannelFancyList *list = (GuiIRCChannelFancyList *) findControlWithTag( IDIRJ_FLS_CHANNELS );
   GuiFancyScrollList *scroll = (GuiFancyScrollList *) findControlWithTag( IDIRJ_FFS_CHANNELS );
   Vector<DataBlockManager::Entry> &defaults = gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_IRC_CHANNEL ];

   if( !defaults.size() )
      scroll->setIrcListInteractive( false );
   for( Int32 i = 0; i < defaults.size(); i++ )
   {
      SSIRCChannelBlock *def = (SSIRCChannelBlock *) defaults[ i ].object;
      IRCClient::Channel *known = m_client->findChannel( def->name, false );
      if( known )
         list->addChannel( known->name, known->topic, false );
      else
         list->addChannel( def->name, def->topic, false );
   }
}

// A click on the list copies the channel into the name edit.  The "list all" button
// asks the IRC server for every channel (the button stays inactive until the answer).  OK needs a name: it goes to $IRCMsg::Channel and the key to
// $IRCMsg::Key, and without one the "select a channel" error is posted and the message stops.  Cancel empties the channel buffer.  The responder
// chain gets the rest.
//@WRITTEN 0x004c4620 SimGui::GuiIRCJoinControl::onMessage
DWORD GuiIRCJoinControl::onMessage( SimObject *sender, DWORD msg )
{
   char buf[ 256 ];

   switch( msg )
   {
      case IDIRJ_FLS_CHANNELS:
      {
         GuiActiveTextEdit *edit = (GuiActiveTextEdit *) findControlWithTag( IDIRJ_EDT_CHANNEL );
         GuiIRCChannelFancyList *list = (GuiIRCChannelFancyList *) findControlWithTag( IDIRJ_FLS_CHANNELS );
         if( edit && list )
         {
            const char *channel = list->getSelectedChannel();
            if( channel )
               edit->setText( channel );
         }
         break;
      }
      case IDIRJ_CBX_LISTALL:
      {
         GuiButton *listAll = (GuiButton *) findControlWithTag( IDIRJ_CBX_LISTALL );
         GuiIRCChannelFancyList *list = (GuiIRCChannelFancyList *) findControlWithTag( IDIRJ_FLS_CHANNELS );
         list->clearChannels();
         m_client->setNotifyObject( this );
         m_client->requestChannelList();
         listAll->active = false;
         break;
      }
      case IDDLG_OK:
      {
         ((GuiActiveTextEdit *) findControlWithTag( IDIRJ_EDT_CHANNEL ))->getText( buf );
         if( strlen( buf ) )
            Console->setVariable( "$IRCMsg::Channel", buf );
         else
         {
            Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_ERR_SELECT_CHANNEL ) );
            root->onMessage( NULL, IDDLG_ERROR );
            return 0;
         }
         ((TextEdit *) findControlWithTag( IDIRJ_EDT_PASSWORD ))->getText( buf );
         if( strlen( buf ) )
            Console->setVariable( "$IRCMsg::Key", buf );
         break;
      }
      case IDDLG_CANCEL:
         m_channel[ 0 ] = 0;
         break;
   }
   return Parent::onMessage( sender, msg );
}

// The IRC client's answer to the list request (IDIRC_CHANNEL_LIST): every channel it listed goes
// into the list, the default channels after them, the list is made interactive and filtered by the name edit, and the button wakes again.
//@WRITTEN 0x004c4798 SimGui::GuiIRCJoinControl::onSimMessageEvent
bool GuiIRCJoinControl::onSimMessageEvent( const SimMessageEvent *event )
{
   switch( event->message )
   {
      case IDIRC_CHANNEL_LIST:
      {
         VectorPtr<IRCClient::Channel *> *channels = m_client->getChannelList();
         TextEdit *edit = (TextEdit *) findControlWithTag( IDIRJ_EDT_CHANNEL );
         GuiIRCChannelFancyList *list = (GuiIRCChannelFancyList *) findControlWithTag( IDIRJ_FLS_CHANNELS );
         GuiFancyScrollList *scroll = (GuiFancyScrollList *) findControlWithTag( IDIRJ_FFS_CHANNELS );
         char buf[ 256 ];

         if( list )
         {
            scroll->setIrcListInteractive( true );
            for( Int32 i = 0; i < channels->size(); i++ )
               list->addChannel( (*channels)[ i ]->name, (*channels)[ i ]->topic, false );
            populateChannelList();
            edit->getText( buf );
            list->showMatches( buf );
         }
         ((GuiButton *) findControlWithTag( IDIRJ_CBX_LISTALL ))->active = true;
         return true;
      }
   }
   return false;
}

// Handles message events; everything else goes to the parent.
//@WRITTEN 0x004c4870 SimGui::GuiIRCJoinControl::processEvent
bool GuiIRCJoinControl::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimMessageEvent );
   }
   return Parent::processEvent( event );
}

//=============================================================================================================================
// GuiIRCChannelPropsControl
//=============================================================================================================================

}  // namespace SimGui
