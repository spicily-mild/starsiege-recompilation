#include "guiButton.h"
#include "ircClient.h"
#include "ssGuiIRCDialogs.h"

namespace SimGui
{
enum
{
   IDSTR_IRC_BAN_ADDRESS   = IDIRC_BAN_ADDRESS, // 'Please enter the address of the person you wish to ban'
   IDSTR_IRC_UNBAN_ADDRESS = IDIRC_UNBAN_ADDRESS  // 'Please enter the address of the person you wish to unban'
};

// A Control with the two vtables; nothing is cleared.
//@WRITTEN 0x004c197c SimGui::GuiIRCBanControl::GuiIRCBanControl
GuiIRCBanControl::GuiIRCBanControl()
{
}


//@WRITTEN 0x004c1998 SimGui::GuiIRCBanControl::~GuiIRCBanControl
GuiIRCBanControl::~GuiIRCBanControl()
{
}

// The four controls are found and made inactive, the IRC client is told to notify this
// control and asked for the current channel's bans; $IRCMsg::BanUser (the person the dialog was opened for) is looked up with a WHO.
//@WRITTEN 0x004c19cc SimGui::GuiIRCBanControl::onWake
void GuiIRCBanControl::onWake()
{
   char buf[ 256 ];

   m_banButton = (GuiButton *) findControlWithTag( IDIRB_CTL_BTN_BAN );
   m_unbanButton = (GuiButton *) findControlWithTag( IDIRB_CTL_BTN_UNBAN );
   m_address = (TextEdit *) findControlWithTag( IDIRB_CTL_EDT_BAN );
   m_banList = (GuiTextList *) findControlWithTag( IDIRB_CTL_LBX_BAN );
   m_address->setText( "" );
   m_address->active = false;
   m_banButton->active = false;
   m_unbanButton->active = false;
   m_banList->active = false;

   m_client = IRCClient::find( manager );
   m_client->setNotifyObject( this );
   IRCClient::Channel *channel = m_client->findChannel( NULL, false );
   m_client->requestBanList( channel->name );

   const char *user;
   if( ( user = Console->getVariable( "$IRCMsg::BanUser" ) ) != NULL )
   {
      sprintf( buf, "/WHO %s", user );
      m_client->send( buf );
   }
   m_whoArrived = false;
   m_banListArrived = false;
}

// The ban list answer fills the list; the end of the WHO answer puts the person's address (a *!*host mask when
// it has a host) into the edit.  Both arrivals wake the controls.
//@WRITTEN 0x004c1af4 SimGui::GuiIRCBanControl::onSimMessageEvent
bool GuiIRCBanControl::onSimMessageEvent( const SimMessageEvent *event )
{
   char buf[ 256 ];
   char *host;

   switch( event->message )
   {
      case IDIRC_BAN_LIST:
      {
         VectorPtr<const char *> *bans = m_client->getBanList();
         for( Int32 i = 0; i < bans->size(); i++ )
            m_banList->addEntryBack( (*bans)[ i ] );
         m_banListArrived = true;
         if( m_whoArrived )
         {
            m_address->active = true;
            m_banButton->active = true;
            m_unbanButton->active = true;
            m_banList->active = true;
         }
         break;
      }
      case IDIRC_END_OF_WHO:
      {
         IRCClient::Person *person = m_client->findPerson( Console->getVariable( "$IRCMsg::BanUser" ) );
         if( person )
         {
            if( ( host = strchr( person->identity, '@' ) ) != NULL )
               sprintf( buf, "*!*%s", host );
            else
               strcpy( buf, person->identity );
            m_address->setText( buf );
         }
         m_whoArrived = true;
         if( m_banListArrived )
         {
            m_address->active = true;
            m_banButton->active = true;
            m_unbanButton->active = true;
            m_banList->active = true;
         }
         break;
      }
   }
   return true;
}


//@WRITTEN 0x004c1c68 SimGui::GuiIRCBanControl::processEvent
bool GuiIRCBanControl::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimMessageEvent );
   }
   return Parent::processEvent( event );
}

// Picking a ban copies it into the edit.  BAN sends "/MODE <channel> +b <address>" and lists
// the address (unless it is listed already); unban sends "-b" and removes the entry, keeping a row selected; without an address, or without a
// channel, the "enter the address" error is posted.  The responder chain gets the rest.
//@WRITTEN 0x004c1c80 SimGui::GuiIRCBanControl::onMessage
DWORD GuiIRCBanControl::onMessage( SimObject *sender, DWORD msg )
{
   Int32 index;
   char banAddress[ 256 ];
   char banCommand[ 256 ];
   char banSpare[ 256 ];
   char unbanAddress[ 256 ];
   char unbanCommand[ 256 ];
   char unbanSpare[ 256 ];

   switch( msg )
   {
      case IDIRB_CTL_LBX_BAN:
      {
         const char *picked = m_banList->getSelectedText();
         if( picked )
            m_address->setText( picked );
         break;
      }
      case IDIRB_CTL_BTN_BAN:
      {
         m_address->getText( banAddress );
         IRCClient::Channel *channel = m_client->findChannel( NULL, false );
         if( strlen( banAddress ) && channel )
         {
            if( m_banList->findEntry( banAddress ) == -1 )
            {
               sprintf( banCommand, "/MODE %s +b %s", channel->name, banAddress );
               m_client->send( banCommand );
               m_banList->addEntryBack( banAddress );
            }
         }
         else
         {
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( manager, IDSTR_IRC_BAN_ADDRESS ) );
            root->onMessage( this, IDDLG_ERROR );
         }
         break;
      }
      case IDIRB_CTL_BTN_UNBAN:
      {
         m_address->getText( unbanAddress );
         IRCClient::Channel *channel = m_client->findChannel( NULL, false );
         if( strlen( unbanAddress ) && channel )
         {
            if( ( index = m_banList->findEntry( unbanAddress ) ) != -1 )
            {
               sprintf( unbanCommand, "/MODE %s -b %s", channel->name, unbanAddress );
               m_client->send( unbanCommand );
               m_banList->setSelectedIndex( index );
               m_banList->removeSelectedListRow();
               m_banList->setSelectedIndex( index );
               if( m_banList->getSelectedIndex() == -1 )
                  m_banList->setSelectedIndex( index - 1 );
               if( m_banList->getNumEntries() == 0 )
                  m_address->setText( "" );
            }
         }
         else
         {
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( manager, IDSTR_IRC_UNBAN_ADDRESS ) );
            root->onMessage( this, IDDLG_ERROR );
         }
         break;
      }
   }
   return Parent::onMessage( sender, msg );
}

}
