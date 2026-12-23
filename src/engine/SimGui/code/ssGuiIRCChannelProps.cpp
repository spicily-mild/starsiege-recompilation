#include "ssTags.h"
#include "guiButton.h"
#include "ircClient.h"
#include "ssGuiIRCDialogs.h"
#include "guiTextWrap.h"

namespace SimGui
{


//@WRITTEN 0x004c2c90 SimGui::GuiIRCChannelPropsControl::GuiIRCChannelPropsControl
GuiIRCChannelPropsControl::GuiIRCChannelPropsControl()
{
   m_client = NULL;
   m_canSetTopic = false;
   m_canSetModes = false;
}


//@WRITTEN 0x004c2cc4 SimGui::GuiIRCChannelPropsControl::~GuiIRCChannelPropsControl
GuiIRCChannelPropsControl::~GuiIRCChannelPropsControl()
{
}

// The person's role in the current channel decides what may be edited (operators everything; a speaker or spectator
// of a channel that is not topic-locked the topic) and which banner is shown.  The checks, the topic, the user limit and the password take the
// channel's state; the controls are then made active as the role allows.
//@WRITTEN 0x004c2cf8 SimGui::GuiIRCChannelPropsControl::onWake
void GuiIRCChannelPropsControl::onWake()
{
   char buf[ 16 ];
   GuiButton *check;
   TextEdit *edit;

   m_canSetTopic = false;
   m_canSetModes = false;
   m_client = IRCClient::find( manager );
   IRCClient::Person *me = m_client->getMe();
   IRCClient::Channel *channel = m_client->findChannel( NULL, false );
   TextWrap *banner = (TextWrap *) findControlWithTag( IDIRP_CTL_WRP_BANNER );

   if( me && channel )
   {
      IRCClient::PersonInfo *info = channel->findPerson( me->nick );
      if( info )
      {
         if( info->flags & IRCClient::PERSON_OPERATOR )
         {
            m_canSetTopic = true;
            m_canSetModes = true;
            banner->setText( SimTagDictionary::getString( manager, IDSTR_CHANPROPS_OPER_BANNER ) );
         }
         else if( !( channel->flags & IRCClient::CHANNEL_TOPIC_LIMITED ) )
         {
            m_canSetTopic = true;
            m_canSetModes = false;
            if( ( info->flags & IRCClient::PERSON_SPEAKER ) || !( channel->flags & IRCClient::CHANNEL_MODERATED ) )
               banner->setText( SimTagDictionary::getString( manager, IDSTR_CHANPROPS_SPKR_BANNER ) );
            else
               banner->setText( SimTagDictionary::getString( manager, IDSTR_CHANPROPS_SPEC_BANNER ) );
         }
         else
         {
            m_canSetTopic = false;
            m_canSetModes = false;
            banner->setText( SimTagDictionary::getString( manager, IDSTR_CHANPROPS_NOT_OPER_BANNER ) );
         }
      }

      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_MODERATED );
      check->setMode( ( channel->flags & IRCClient::CHANNEL_MODERATED ) != 0 );
      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_TOPIC_ANYONE );
      check->setMode( !( channel->flags & IRCClient::CHANNEL_TOPIC_LIMITED ) );
      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_INVITE_ONLY );
      check->setMode( ( channel->flags & IRCClient::CHANNEL_INVITE ) != 0 );
      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_HIDDEN );
      check->setMode( ( channel->flags & IRCClient::CHANNEL_SECRET ) != 0 );
      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_PRIVATE );
      check->setMode( ( channel->flags & IRCClient::CHANNEL_PRIVATE ) != 0 );

      edit = (TextEdit *) findControlWithTag( IDIRP_CTL_EDT_TOPIC );
      edit->setText( channel->topic ? channel->topic : "" );
      edit = (TextEdit *) findControlWithTag( IDIRP_CTL_EDT_USER_LIMIT );
      if( channel->personLimit > 0 )
      {
         sprintf( buf, "%d", channel->personLimit );
         edit->setText( buf );
      }
      else
         edit->setText( "0" );
      edit = (TextEdit *) findControlWithTag( IDIRP_CTL_EDT_PASSWORD );
      edit->setText( channel->key ? channel->key : "" );

      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_USER_LIMIT );
      check->setMode( channel->personLimit > 0 );
      check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_PASSWORD );
      check->setMode( channel->key && strlen( channel->key ) );
   }

   ActiveCtrl *ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_EDT_TOPIC );
   ctrl->active = m_canSetTopic;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_MODERATED );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_SET_TOPIC_ANYONE );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_INVITE_ONLY );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_HIDDEN );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_PRIVATE );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_SET_USER_LIMIT );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_EDT_USER_LIMIT );
   ctrl->active = m_canSetModes && channel && channel->personLimit > 0;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_CHK_SET_PASSWORD );
   ctrl->active = m_canSetModes;
   ctrl = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_EDT_PASSWORD );
   ctrl->active = m_canSetModes && channel && ( channel->key && strlen( channel->key ) );
}

// The private and hidden checks exclude each other; the user limit and password checks wake their edits.  OK
// compares everything with the channel's state and sends only the changes: /topic, and one /MODE line with the flag letters, +l / -l, +k (the
// password change), or a /MODE -k line of its own.  The responder chain gets the message after.
//@WRITTEN 0x004c3114 SimGui::GuiIRCChannelPropsControl::onMessage
DWORD GuiIRCChannelPropsControl::onMessage( SimObject *sender, DWORD msg )
{
   size_t modeLen;
   char topicCommand[ 256 ];
   char modeCommand[ 256 ];
   char text[ 50 ];
   char keyCommand[ 256 ];
   GuiButton *check;
   TextEdit *edit;

   switch( msg )
   {
      case IDIRP_CTL_CHK_SET_USER_LIMIT:
      {
         GuiButton *check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_USER_LIMIT );
         ActiveCtrl *edit = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_EDT_USER_LIMIT );
         edit->active = check->m_checked;
         edit->setUpdate();
         break;
      }
      case IDIRP_CTL_CHK_SET_PASSWORD:
      {
         GuiButton *check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_PASSWORD );
         ActiveCtrl *edit = (ActiveCtrl *) findControlWithTag( IDIRP_CTL_EDT_PASSWORD );
         edit->active = check->m_checked;
         edit->setUpdate();
         break;
      }
      case IDIRP_CTL_CHK_PRIVATE:
      {
         GuiButton *priv = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_PRIVATE );
         GuiButton *hidden = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_HIDDEN );
         if( priv->m_checked )
         {
            hidden->m_checked = false;
            hidden->setUpdate();
         }
         break;
      }
      case IDIRP_CTL_CHK_HIDDEN:
      {
         GuiButton *hidden = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_HIDDEN );
         GuiButton *priv = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_PRIVATE );
         if( hidden->m_checked )
         {
            priv->m_checked = false;
            priv->setUpdate();
         }
         break;
      }
      case IDDLG_OK:
      {
         modeLen = 0;
         memset( modeCommand, 0, sizeof modeCommand );
         memset( text, 0, sizeof text );
         memset( keyCommand, 0, sizeof keyCommand );
         memset( topicCommand, 0, sizeof topicCommand );

         IRCClient::Channel *channel = m_client->findChannel( NULL, false );
         if( channel && stricmp( channel->name, "status" ) )
         {
            if( m_canSetTopic )
            {
               ((TextEdit *) findControlWithTag( IDIRP_CTL_EDT_TOPIC ))->getText( text );
               if( !channel->topic || strcmp( text, channel->topic ) )
                  sprintf( topicCommand, "/TOPIC %s :%s", channel->name, text );
            }
            if( m_canSetModes )
            {
               modeLen = sprintf( modeCommand, "/MODE %s ", channel->name );
               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_USER_LIMIT );
               edit = (TextEdit *) findControlWithTag( IDIRP_CTL_EDT_USER_LIMIT );
               if( check->m_checked )
               {
                  edit->getText( text );
                  if( !strlen( text ) )
                     strcpy( text, "0" );
                  if( atol( text ) > 0 )
                  {
                     if( !( channel->flags & IRCClient::CHANNEL_LIMITED ) || atol( text ) != channel->personLimit )
                        sprintf( modeCommand + strlen( modeCommand ), "+l %s ", text );
                  }
                  else if( channel->flags & IRCClient::CHANNEL_LIMITED )
                     strcat( modeCommand, "-l " );
               }
               else if( channel->flags & IRCClient::CHANNEL_LIMITED )
                  strcat( modeCommand, "-l " );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_PASSWORD );
               edit = (TextEdit *) findControlWithTag( IDIRP_CTL_EDT_PASSWORD );
               if( check->m_checked )
               {
                  edit->getText( text );
                  if( channel->flags & IRCClient::CHANNEL_HAS_KEY )
                  {
                     if( !strlen( text ) || ( channel->key && strcmp( text, channel->key ) ) )
                        sprintf( keyCommand, "/MODE %s -k %s", channel->name, channel->key );
                  }
                  if( strlen( text ) )
                  {
                     if( !( channel->flags & IRCClient::CHANNEL_HAS_KEY ) || strcmp( channel->key, text ) )
                        sprintf( modeCommand + strlen( modeCommand ), "+k %s ", text );
                  }
               }
               else if( ( channel->flags & IRCClient::CHANNEL_HAS_KEY ) && channel->key )
                  sprintf( keyCommand, "/MODE %s -k %s", channel->name, channel->key );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_MODERATED );
               if( check->m_checked )
               {
                  if( !( channel->flags & IRCClient::CHANNEL_MODERATED ) )
                     strcat( modeCommand, "+m" );
               }
               else if( channel->flags & IRCClient::CHANNEL_MODERATED )
                  strcat( modeCommand, "-m" );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_SET_TOPIC_ANYONE );
               if( check->m_checked )
               {
                  if( channel->flags & IRCClient::CHANNEL_TOPIC_LIMITED )
                     strcat( modeCommand, "-t" );
               }
               else if( !( channel->flags & IRCClient::CHANNEL_TOPIC_LIMITED ) )
                  strcat( modeCommand, "+t" );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_INVITE_ONLY );
               if( check->m_checked )
               {
                  if( !( channel->flags & IRCClient::CHANNEL_INVITE ) )
                     strcat( modeCommand, "+i" );
               }
               else if( channel->flags & IRCClient::CHANNEL_INVITE )
                  strcat( modeCommand, "-i" );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_HIDDEN );
               if( check->m_checked )
               {
                  if( !( channel->flags & IRCClient::CHANNEL_SECRET ) )
                     strcat( modeCommand, "+s" );
               }
               else if( channel->flags & IRCClient::CHANNEL_SECRET )
                  strcat( modeCommand, "-s" );

               check = (GuiButton *) findControlWithTag( IDIRP_CTL_CHK_PRIVATE );
               if( check->m_checked )
               {
                  if( !( channel->flags & IRCClient::CHANNEL_PRIVATE ) )
                     strcat( modeCommand, "+p" );
               }
               else if( channel->flags & IRCClient::CHANNEL_PRIVATE )
                  strcat( modeCommand, "-p" );
            }
         }
         if( strlen( topicCommand ) )
            m_client->send( topicCommand );
         if( strlen( keyCommand ) )
            m_client->send( keyCommand );
         if( strlen( modeCommand ) > modeLen )
            m_client->send( modeCommand );
         break;
      }
   }
   return Parent::onMessage( sender, msg );
}

}
