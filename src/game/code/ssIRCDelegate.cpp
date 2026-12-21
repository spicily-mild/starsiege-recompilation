#include "simGuiTextEdit.h"
#include "simGuiTextWrap.h"
#include "guiButton.h"
#include "fearGuiIRCHelpControl.h"
#include "ircDelegate.h"

namespace SimGui
{

// The server-password dialog is tagged with its prompt string's id.
enum
{
   IDDLG_IRC_JOIN_SERVER   = IDSTR_PASSWORD
};

// The chat screen's own control tags: the controls bindIrcChatControls looks up, and the messages the buttons post
// (a button posts its own tag).
enum
{
   IDCTG_IRC_WHOIS       = IDIRC_MENUOPT_WHOIS_USER,
   IDCTG_IRC_JOIN_NICK   = IDIRC_MENUOPT_PRIVATE_CHAT,
   IDCTG_IRC_PING        = IDIRC_MENUOPT_PING_USER,
   IDCTG_IRC_CHAN_PROPS  = IDIRC_MENUOPT_CHANNEL_PROPERTIES,
   IDCTG_IRC_BAN         = IDIRC_MENUOPT_BAN,
   IDCTG_IRC_KICK        = IDIRC_MENUOPT_KICK,
   IDCTG_IRC_CHAN_LIST   = IDIRC_LST_CHANNELS,
   IDCTG_IRC_NICK_LIST   = IDIRC_LST_PEOPLE,
   IDCTG_IRC_MESSAGES    = IDIRC_FMT_MESSAGES,
   IDCTG_IRC_COMMAND     = IDIRC_EDT_MESSAGE,
   IDCTG_IRC_OPTIONS     = IDIRC_BTN_OPTIONS,
   IDCTG_IRC_JOIN        = IDIRC_BTN_JOIN,
   IDCTG_IRC_PART        = IDIRC_MENUOPT_LEAVE,
   IDCTG_IRC_IGNORE      = IDIRC_MENUOPT_IGNORE,
   IDCTG_IRC_INVITE      = IDIRC_MENUOPT_INVITE,
   IDCTG_IRC_PRIVMSG     = IDIRC_BTN_WHISPER,
   IDCTG_IRC_ACTION      = IDIRC_BTN_ACTION,
   IDCTG_IRC_AWAY        = IDIRC_MENUOPT_AWAY,
   IDCTG_IRC_OPERATOR    = IDIRC_MENUOPT_OPER,
   IDCTG_IRC_LEAVE       = IDIRC_BTN_EXIT,
   IDCTG_IRC_STATUS      = IDIRC_FMT_CHANNEL,
   IDCTG_IRC_SCROLL      = IDIRC_SCR_MESSAGES,
   IDCTG_IRC_SPECTATOR   = IDIRC_MENUOPT_SPEC,
   IDCTG_IRC_SPEAKER     = IDIRC_MENUOPT_SPKR
};

// The IRC chat line, as simGuiPersTags.cpp's GuiIRCTextEdit declares it (tag SGit, 0x470 bytes).  A view: this file only calls
// addHistory.
class GuiIRCTextEdit : public TextEdit
{
public:
   void addHistory(const char *line);
};


//@WRITTEN 0x0052cf60 SimGui::IRCDelegate::IRCDelegate
IRCDelegate::IRCDelegate()
{
   m_channelId = -1;
   m_dialogDepth = 0;
   m_pendingMsg = 0;
   m_cursor = NULL;
}

//@WRITTEN 0x0052cfb4 SimGui::IRCDelegate::~IRCDelegate
IRCDelegate::~IRCDelegate()
{
}

//@WRITTEN 0x0052cfe8 SimGui::IRCDelegate::onAdd
bool IRCDelegate::onAdd()
{
   if (Parent::onAdd())
   {
      m_client = IRCClient::find(manager);
      m_client->setNotifyObject(this);
      m_canvas = static_cast<Canvas *>(manager->findObject("simCanvas"));
      m_timer.reset();
      return true;
   }
   return false;
}

//@WRITTEN 0x0052d048 SimGui::IRCDelegate::pushDialogByName
void IRCDelegate::pushDialogByName(const char *name)
{
   Console->evaluatef("GuiPushDialog(simCanvas, \"%s\");", name);
}

//@WRITTEN 0x0052d060 SimGui::IRCDelegate::bindIrcChatControls
void IRCDelegate::bindIrcChatControls(Control *content)
{
   m_channels = static_cast<GuiIRCListBox *>(content->findControlWithTag(IDCTG_IRC_CHAN_LIST));
   m_nicks    = static_cast<GuiIRCListBox *>(content->findControlWithTag(IDCTG_IRC_NICK_LIST));
   m_leaveCtrl  = static_cast<ActiveCtrl *>(content->findControlWithTag(IDCTG_IRC_LEAVE));
   m_privMsgCtrl  = static_cast<ActiveCtrl *>(content->findControlWithTag(IDCTG_IRC_PRIVMSG));
   m_panelA0  = static_cast<ActiveCtrl *>(content->findControlWithTag(IDCTG_IRC_ACTION));
   m_panelA4  = static_cast<ActiveCtrl *>(content->findControlWithTag(IDCTG_IRC_JOIN));
   m_panelA8  = static_cast<ActiveCtrl *>(content->findControlWithTag(IDCTG_IRC_OPTIONS));
   m_edit     = static_cast<GuiIRCTextEdit *>(content->findControlWithTag(IDCTG_IRC_COMMAND));
   m_status   = static_cast<SimpleText *>(content->findControlWithTag(IDCTG_IRC_STATUS));
   m_view     = static_cast<GuiIRCView *>(content->findControlWithTag(IDCTG_IRC_MESSAGES));
   m_scroll   = static_cast<GuiScrollCtrl *>(content->findControlWithTag(IDCTG_IRC_SCROLL));
}

//@WRITTEN 0x0052d130 SimGui::IRCDelegate::setPanelControlsEnabled
void IRCDelegate::setPanelControlsEnabled(bool enabled)
{
   m_edit->active = enabled;
   m_edit->setUpdate();
   m_nicks->active = enabled;
   m_nicks->setUpdate();
   m_channels->active = enabled;
   m_channels->setUpdate();
   m_privMsgCtrl->active = enabled;
   m_privMsgCtrl->setUpdate();
   m_panelA0->active = enabled;
   m_panelA0->setUpdate();
}

//@WRITTEN 0x0052d1a0 SimGui::IRCDelegate::onNewContentControl
void IRCDelegate::onNewContentControl(Control *oldGui, Control *newGui)
{
   SimMessageEvent ev;

   bindIrcChatControls(newGui);
   m_leaveCtrl->active = true;
   m_panelA8->active = true;
   m_canvas->setHelpCtrl(new GuiIRCHelpCtrl);
   m_nicks->setListKind(1);
   m_channels->setListKind(2);

   if (m_client->getState() == IDIRC_CONNECTED)
   {
      if (m_client->getChannels()->size() <= 1)
         onMessage(this, IDCTG_IRC_JOIN);
      else
         setPanelControlsEnabled(true);
   }
   else
   {
      setPanelControlsEnabled(false);
      if (m_client->getState() == IDIRC_DISCONNECTED)
      {
         if ((ev.message = Console->getIntVariable("$IRCMsg::ConnectMsg", 0)))
            handleIrcDialogAction(&ev);
         else
            pushDialogByName("IRCOptions.dlg");
      }
   }
}

//@WRITTEN 0x0052d2d0 SimGui::IRCDelegate::handleIrcDialogAction
bool IRCDelegate::handleIrcDialogAction(const SimMessageEvent *event)
{
   char buf[1025];

   switch (event->message)
   {
      case IDIRC_CONNECTED:
      {
         IRCClient::Channel *channel = m_client->findChannel(NULL);

         if (m_client->getChannels()->size() > 1)
         {
            setPanelControlsEnabled(true);
            m_leaveCtrl->active = true;
            m_panelA8->active = true;
            break;
         }

         if (channel)
         {
            if (strlen(channel->topic))
               sprintf(buf, "%s - %s", channel->name, channel->topic);
            else
            {
               strcpy(buf, channel->name);
               if (!strcmp(buf, "Status"))
                  strcpy(buf, SimTagDictionary::getString(IDSTR_ADN_STATUS));
            }
         }
         else
            buf[0] = 0;

         m_status->setText(buf);
         onMessage(this, IDCTG_IRC_JOIN);
         break;
      }

      case IDIRC_INVITED:
         pushDialogByName("IRCInvited.dlg");
         break;

      case IDIRC_ERROR:
      case IDIRC_ERR_DROPPED:
      case IDIRC_ERR_CONNECT:
      case IDIRC_ERR_HOSTNAME:
      case IDIRC_ERR_RECONNECT:
      case IDIRC_ERR_TIMEOUT:
         pushDialogByName("IRCOptions.dlg");
         break;

      case IDIRC_KICK:
         Console->setVariable("$Dlg::Error", Console->getVariable("$IRCMsg::Status"));
         m_canvas->onMessage(this, IDDLG_ERROR);
         break;

      case IDIRC_CHANNEL_FULL:
         Console->setVariable("$Dlg::Error", Console->getVariable("$IRCMsg::Status"));
         m_canvas->onMessage(this, IDDLG_ERROR);
         break;

      case IDIRC_INVITE_ONLY:
         Console->setVariable("$Dlg::Error", Console->getVariable("$IRCMsg::Status"));
         m_canvas->onMessage(this, IDDLG_ERROR);
         break;

      case IDIRC_BANNED_CH:
         Console->setVariable("$Dlg::Error", Console->getVariable("$IRCMsg::Status"));
         m_canvas->onMessage(this, IDDLG_ERROR);
         break;

      case IDIRC_CHANNEL_HAS_KEY:
         pushDialogByName("IRCJoin.dlg");
         Console->setVariable("$Dlg::Error", Console->getVariable("$IRCMsg::Status"));
         m_canvas->onMessage(this, IDDLG_ERROR);
         break;
   }

   return true;
}

//@WRITTEN 0x0052d5cc SimGui::IRCDelegate::processEvent
bool IRCDelegate::processEvent(const SimEvent *event)
{
   switch (event->type)
   {
      case SimMessageEventType:
         return handleIrcDialogAction(static_cast<const SimMessageEvent *>(event));
   }
   return Parent::processEvent(event);
}

//@WRITTEN 0x0052d5e4 SimGui::IRCDelegate::preRender
void IRCDelegate::preRender()
{
   Point2I             savedPos;
   Point2I             ext;
   Resource<GFXFont>   font;
   IRCClient::Channel *channel;
   char                buf[1025];

   channel = m_client->findChannel(NULL);

   if (m_timer.getElapsed() >= 0.1f)
   {
      VectorPtr<IRCClient::Channel *> *channels = m_client->getChannels();

      savedPos = m_channels->position;
      m_channels->clearEntries();
      for (int i = 0; i < channels->size(); i++)
         m_channels->addListRowWithData((*channels)[i]->name,
            ((*channels)[i]->newMessages() && channel != (*channels)[i]) ? IDBMP_IRC_MESG : 0,
            (*channels)[i]->isPrivate() ? IDBMP_IRC_LOCK : 0,
            0);
      m_channels->resize(savedPos, m_channels->extent);
      m_channels->setSelectedIndex(channel ? m_channels->findEntry(channel->name) : -1);

      if (channel)
      {
         const char *selected = m_nicks->getSelectedText();
         if (!selected)
            selected = "";
         strcpy(buf, selected);
         selected = "";   // dead: the original's pool holds a second "" here that nothing refers to; the statement's exact form is unknown (maintainer's ruling, 2026-11-25)

         savedPos = m_nicks->position;
         m_nicks->clearEntries();
         for (int i = 0; i < channel->members.size(); i++)
         {
            IRCClient::PersonInfo &info = channel->members[i];
            Int32 icon;

            if (info.person->flags & IRCClient::PERSON_IGNORE)
               icon = IDBMP_IRC_IGNORE;
            else if (info.person->flags & IRCClient::PERSON_AWAY)
               icon = IDBMP_IRC_AWAY;
            else if (info.flags & IRCClient::PERSON_OPERATOR)
               icon = IDBMP_IRC_OPER_SMALL;
            else if ((info.flags & IRCClient::PERSON_SPEAKER) || !(channel->flags & IRCClient::CHANNEL_MODERATED))
               icon = IDBMP_IRC_SPKR_SMALL;
            else
               icon = IDBMP_IRC_SPEC_SMALL;
            m_nicks->addListRowWithData(info.person->nick, icon, 0, info.flags | info.person->flags);
         }
         m_nicks->resize(savedPos, m_nicks->extent);
         m_nicks->setSelectedIndex(buf[0] ? m_nicks->findEntry(buf) : -1);
      }
   }

   if (channel)
   {
      if (strlen(channel->topic))
         sprintf(buf, "%s - %s", channel->name, channel->topic);
      else
      {
         strcpy(buf, channel->name);
         if (!strcmp(buf, "Status"))
            strcpy(buf, SimTagDictionary::getString(IDSTR_ADN_STATUS));
      }

      font = m_status->getFont();
      if (bool(font))
      {
         ext = m_status->extent;
         if (font->getStrWidth(buf) > ext.x)
         {
            ext.x -= font->getStrWidth(" ...");
            while (font->getStrWidth(buf) > ext.x)
               buf[strlen(buf) - 1] = 0;
            strcat(buf, " ...");
         }
      }
   }
   else
      buf[0] = 0;

   m_status->setText(buf);
   m_status->setUpdate();
   m_panelA4->active = (m_client->getState() == IDIRC_CONNECTED && !m_dialogDepth);
   m_panelA4->setUpdate();

   if (channel)
   {
      if (channel->id != m_channelId || !m_cursor)
      {
         m_view->clear();
         m_channelId = channel->id;
         m_cursor = channel->messages.getHead();
         while (m_cursor)
         {
            m_view->addMessage(m_cursor->text);
            m_cursor = m_cursor->next;
         }
         m_cursor = channel->messages.getTail();
         channel->flags &= ~IRCClient::CHANNEL_NEWMESSAGE;
         m_scroll->scrollTo(0.0f, 1.0f);
      }
      else if (channel->newMessages())
      {
         m_cursor = m_cursor->next;
         while (m_cursor)
         {
            m_view->addMessage(m_cursor->text);
            m_cursor = m_cursor->next;
         }
         m_cursor = channel->messages.getTail();
         channel->flags &= ~IRCClient::CHANNEL_NEWMESSAGE;
         m_scroll->scrollTo(0.0f, 1.0f);
      }
   }
}

//@WRITTEN 0x0052db24 SimGui::IRCDelegate::onKeyDown
void IRCDelegate::onKeyDown(const Event &event)
{
   if (m_edit->active && !m_dialogDepth && isprint(event.ascii))
   {
      if (m_canvas->getFirstResponder() != static_cast<Responder *>(m_edit))
      {
         m_canvas->makeFirstResponder(m_edit);
         m_edit->onKeyDown(event);
         return;
      }
   }
   Responder::onKeyDown(event);
}

//@WRITTEN 0x0052dba0 SimGui::IRCDelegate::onMessage
DWORD IRCDelegate::onMessage(SimObject *sender, DWORD message)
{
   char buf[256];

   switch (message)
   {
      case IDCTG_IRC_COMMAND:
      {
         IRCClient::Person *me = m_client->getMe();

         if (me)
         {
            if (!m_pendingMsg && (me->flags & IRCClient::PERSON_AWAY))
            {
               m_pendingMsg = message;
               pushDialogByName("IRCAway.dlg");
            }
            else
            {
               m_edit->getText(buf);
               m_edit->addHistory(buf);
               m_client->send(buf);
               m_edit->setText("");
            }
         }
         return 0;
      }

      case IDCTG_IRC_CHAN_LIST:
      {
         const char         *selected = m_channels->getSelectedText();
         IRCClient::Channel *current  = m_client->findChannel(NULL);

         if (selected && current && strcmp(selected, current->name))
            m_client->setCurrentChannel(selected);
         return 0;
      }

      case IDCTG_IRC_JOIN:
         Console->setVariable("$IRCMsg::Channel", "");
         Console->setVariable("$IRCMsg::Key", "");
         pushDialogByName("IRCJoin.dlg");
         return 0;

      case IDCTG_IRC_PART:
      {
         IRCClient::Channel *channel = m_client->findChannel(NULL);

         if (channel)
         {
            sprintf(buf, "/part %s", channel->name);
            m_client->send(buf);
         }
         return 0;
      }

      case IDCTG_IRC_AWAY:
      {
         IRCClient::Person *me = m_client->getMe();

         if (me)
         {
            if (me->flags & IRCClient::PERSON_AWAY)
               m_client->send("/away");
            else
               pushDialogByName("IRCAway.dlg");
         }
         return 0;
      }

      case IDCTG_IRC_PING:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
         {
            sprintf(buf, "/PING %s", selected);
            m_client->send(buf);
         }
         return 0;
      }

      case IDCTG_IRC_INVITE:
         Console->setVariable("$IRCMsg::InvitePerson", "");
         pushDialogByName("IRCInvite.dlg");
         break;

      case IDCTG_IRC_JOIN_NICK:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
         {
            m_client->findChannel(selected, true);
            sprintf(buf, "/JOIN %s", selected);
            m_client->send(buf);
         }
         return 0;
      }

      case IDCTG_IRC_WHOIS:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
         {
            sprintf(buf, "/WHOIS %s", selected);
            m_client->send(buf);
         }
         return 0;
      }

      case IDCTG_IRC_KICK:
      {
         IRCClient::Channel *channel  = m_client->findChannel(NULL);
         const char         *selected = m_nicks->getSelectedText();

         if (selected && channel && channel->findPerson(selected))
         {
            sprintf(buf, SimTagDictionary::getString(manager, IDSTR_KICK_REASON), selected);
            Console->setVariable("$IRCMsg::KickPerson", selected);
            Console->setVariable("$IRCMsg::DlgBanner", buf);
            pushDialogByName("IRCKick.dlg");
         }
         return 0;
      }

      case IDCTG_IRC_BAN:
      {
         IRCClient::Channel *channel  = m_client->findChannel(NULL);
         const char         *selected = m_nicks->getSelectedText();

         if (selected && channel && channel->findPerson(selected))
         {
            sprintf(buf, SimTagDictionary::getString(manager, IDSTR_PEOPLE_BANNED), channel->name);
            Console->setVariable("$IRCMsg::DlgBanner", buf);
            Console->setVariable("$IRCMsg::BanUser", selected);
            pushDialogByName("IRCBan.dlg");
         }
         return 0;
      }

      case IDCTG_IRC_ACTION:
      {
         IRCClient::Person *me = m_client->getMe();

         if (me)
         {
            m_edit->getText(buf);
            if (strlen(buf))
            {
               if (!m_pendingMsg && (me->flags & IRCClient::PERSON_AWAY))
               {
                  m_pendingMsg = message;
                  pushDialogByName("IRCAway.dlg");
               }
               else
               {
                  m_edit->addHistory(buf);
                  m_client->sendAction(buf);
                  m_edit->setText("");
               }
               return 0;
            }
         }
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERR_ACTION_PARAMS));
         m_canvas->onMessage(NULL, IDDLG_ERROR);
         return 0;
      }

      case IDCTG_IRC_OPTIONS:
         pushDialogByName("IRCOptions.dlg");
         return 0;

      case IDCTG_IRC_PRIVMSG:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected && strcmp(selected, m_client->getMe()->nick))
         {
            m_edit->getText(buf);
            if (strlen(buf))
            {
               m_edit->addHistory(buf);
               m_client->send(buf, selected);
               m_edit->setText("");
               return 0;
            }
         }
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERR_WHISPER_PARAMS));
         m_canvas->onMessage(NULL, IDDLG_ERROR);
         return 0;
      }

      case IDCTG_IRC_IGNORE:
      {
         IRCClient::Channel *channel  = m_client->findChannel(NULL);
         const char         *selected = m_nicks->getSelectedText();

         if (selected && channel)
         {
            IRCClient::PersonInfo *info = channel->findPerson(selected);

            if (info)
               m_client->ignore(selected, !(info->person->flags & IRCClient::PERSON_IGNORE));
         }
         return 0;
      }

      case IDCTG_IRC_OPERATOR:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
            m_client->setOperator(selected);
         return 0;
      }

      case IDCTG_IRC_SPECTATOR:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
            m_client->setSpectator(selected);
         return 0;
      }

      case IDCTG_IRC_SPEAKER:
      {
         const char *selected = m_nicks->getSelectedText();

         if (selected)
            m_client->setSpeaker(selected);
         return 0;
      }

      case IDCTG_IRC_CHAN_PROPS:
      {
         const char *selected = m_channels->getSelectedText();

         if (selected && stricmp(selected, "status"))
            pushDialogByName("IRCChannelProps.dlg");
         return 0;
      }

      case IDCTG_IRC_LEAVE:
         return m_canvas->onMessage(this, IDGUI_MAIN_MENU);
   }

   return Responder::onMessage(sender, message);
}

//@WRITTEN 0x0052e238 SimGui::IRCDelegate::onDialogPush
void IRCDelegate::onDialogPush(Control *oldTopGui, Control *dialogGui, Int32 message)
{
   if (!m_dialogDepth)
   {
      setPanelControlsEnabled(false);
      m_leaveCtrl->active = false;
      m_panelA8->active = false;
   }
   m_dialogDepth++;

   switch (dialogGui->getTag())
   {
      case IDDLG_IRC_INVITED:
      {
         const char *banner  = SimTagDictionary::getString(manager, IDSTR_IRC_INVITED);
         const char *person  = Console->getVariable("$IRCMsg::InvitePerson");
         const char *channel = Console->getVariable("$IRCMsg::InviteChannel");

         if (banner && *banner && person && *person && channel && *channel)
         {
            char *text = new char[strlen(banner) + strlen(person) + strlen(channel) - 3];

            if (text)
            {
               sprintf(text, banner, person, channel);
               static_cast<TextWrap *>(dialogGui->findControlWithTag(IDIRI_CTL_TXT_INVITE))->setText(text);
               delete [] text;
            }
         }
         break;
      }
   }
}

//@WRITTEN 0x0052e340 SimGui::IRCDelegate::onDialogPop
Int32 IRCDelegate::onDialogPop(Control *dialog, Int32 message)
{
   char reply[512];
   char text[256];

   m_dialogDepth--;
   if (!m_dialogDepth)
   {
      m_leaveCtrl->active = true;
      m_panelA8->active = true;
   }

   switch (dialog->getTag())
   {
      case IDDLG_IRC_CONNECT:
      {
         if (message == IDDLG_OK)
         {
            const char *server;
            const char *nick;
            int         port;
            const char *real;

            server = Console->getVariable("$IRCMsg::NewServer");
            port   = Console->getIntVariable("$IRCMsg::NewPort", 0);
            nick   = Console->getVariable("$IRC::NickName");
            real   = Console->getVariable("$IRC::RealName");

            if (m_client->getState() != IDIRC_CONNECTED)
            {
               if (strlen(nick) && strlen(real) && strlen(server))
               {
                  Console->setVariable("$IRC::Server", server);
                  Console->setIntVariable("$IRC::ServerPort", port);
                  m_client->connect();
               }
               return 0;
            }

            if (stricmp(server, Console->getVariable("$IRC::Server")) ||
                port != Console->getIntVariable("$IRC::ServerPort", 0))
            {
               m_client->disconnect();
               Console->setVariable("$IRC::Server", server);
               Console->setIntVariable("$IRC::ServerPort", port);
               m_client->connect();
            }

            IRCClient::Person *me = m_client->getMe();
            if (me && (strcmp(me->nick, nick) || strcmp(me->real, real)))
            {
               sprintf(reply, "/nick %s", nick);
               m_client->send(reply);
            }
         }
         else if (m_client->getState() != IDIRC_CONNECTED)
            return 0;
         break;
      }

      case IDDLG_IRC_JOIN:
      {
         if (message == IDDLG_OK)
         {
            const char *channel = Console->getVariable("$IRCMsg::Channel");
            const char *key     = Console->getVariable("$IRCMsg::Key");

            if (strlen(channel))
            {
               sprintf(reply, "/JOIN %s %s", channel, key);
               m_client->send(reply);
            }
         }
         m_client->setNotifyObject(this);
         break;
      }

      case IDDLG_IRC_AWAY:
      {
         IRCClient::Person *me = m_client->getMe();

         // If they ARE away, they are returning
         if (me && (me->flags & IRCClient::PERSON_AWAY))
         {
            if (message == IDDLG_OK)
               m_client->send("/away");

            if (m_pendingMsg)
            {
               onMessage(this, m_pendingMsg);
               m_pendingMsg = 0;
            }
         }
         // If they are NOT away, they are leaving
         else if (message == IDDLG_OK)
         {
            const char *awayMessage = Console->getVariable("$IRCMsg::AwayMsg");
            sprintf(reply, "/away %s", awayMessage);
            Console->setVariable("$IRCMsg::AwayMsg", "");
            m_client->send(reply);
         }
         break;
      }

      case IDDLG_IRC_JOIN_SERVER:
      {
         if (message == IDDLG_OK)
         {
            TextEdit *address = static_cast<TextEdit *>(dialog->findControlWithTag(IDEDT_DLG_TEXT));
            if (address)
            {
               address->getText(text);
               Console->evaluatef("joinServer($Client::ConnectTo, \"%s\", \"irc.gui\");", text);
            }
         }
         break;
      }

      case IDDLG_IRC_INVITED:
      {
         if (message == IDDLG_OK)
         {
            const char *room = Console->getVariable("$IRCMsg::InviteChannel");
            if (room && *room)
            {
               sprintf(reply, "/join %s", room);
               m_client->send(reply);
            }
         }

         const char *person = Console->getVariable("$IRCMsg::InvitePerson");
         GuiButton *ignore = static_cast<GuiButton *>(dialog->findControlWithTag(IDIRI_CTL_BTN_IGNORE));

         if (person && *person && ignore && ignore->m_checked)
            m_client->ignore(person, true);
         break;
      }

      case IDDLG_IRC_KICK:
      {
         if (message == IDDLG_OK)
         {
            const char         *person;
            IRCClient::Channel *channel;

            channel = m_client->findChannel(NULL);
            person  = Console->getVariable("$IRCMsg::KickPerson");

            if (person && channel)
            {
               const char *reason = Console->getVariable("$IRCMsg::KickReason");

               sprintf(reply, "/kick %s %s :%s",
                  channel->name, person,
                  (reason && *reason) ? reason : "Goodbye");
               m_client->send(reply);
            }
         }
         break;
      }

      case IDDLG_IRC_BAN:
      {
         m_client->setNotifyObject(this);
         break;
      }

      case IDDLG_IRC_INVITE:
      {
         if (message == IDDLG_OK)
         {
            const char         *person  = Console->getVariable("$IRCMsg::InvitePerson");
            IRCClient::Channel *channel = m_client->findChannel(NULL);

            if (channel && person && *person)
            {
               sprintf(reply, "/invite %s %s", person, channel->name);
               m_client->send(reply);
            }
         }
         break;
      }
   }

   if (!m_dialogDepth)
      setPanelControlsEnabled(true);

   return 0;
}

};

// ssWaitRoomDelegate.cpp explains.
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

