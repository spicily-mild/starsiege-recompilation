#include "guiButton.h"
#include "ircClient.h"
#include "ssGuiIRCDialogs.h"

//=============================================================================================================================
// SimGui::GuiIRCConnectControl ('SGic', sizeof 0x1ac = Control's): the root of IRCOptions.dlg ("CHAT
// SETTINGS": nick name, real name, server popup, two checkboxes, OK / cancel).  Appended at the END of the file for the `#line` pins above.
// Without the class the persistent loader cannot build the dialog's root, so the dialog came up as an empty panel nothing could dismiss.
// It adds no data.  Its onWake (slot 44) fills the fields from the $IRC:: console variables; its onMessage
// takes the OK button (message 0x1adb1) and copies the fields back; every other message (cancel) is the
// responder chain's.
//=============================================================================================================================
#include "ssGuiIRCConnectControl.h"

namespace SimGui
{

enum
{
   IDIRC_SERVER_SLOTS          = 10          // $IRC::Server1 .. $IRC::Server9
};

static inline long parsePort(const char *text)
{
   return atol(text);
}

//@WRITTEN 0x004c3800 GuiIRCConnectControl::GuiIRCConnectControl
GuiIRCConnectControl::GuiIRCConnectControl()
{
}

//@WRITTEN 0x004c381c GuiIRCConnectControl::~GuiIRCConnectControl
GuiIRCConnectControl::~GuiIRCConnectControl()
{
}

// The nick and real name fields and the two checkboxes take the saved settings; the server popup lists the default
// server, then $IRC::Server1..9 with their ports, and selects the current $IRC::Server:$IRC::ServerPort.
//@WRITTEN 0x004c3850 GuiIRCConnectControl::onWake
void GuiIRCConnectControl::onWake()
{
   char buf[512];

   ((SimpleText *)findControlWithTag(IDIRD_EDT_NICKNAME))->setText(Console->getVariable("$IRC::NickName"));
   ((SimpleText *)findControlWithTag(IDIRD_EDT_REALNAME))->setText(Console->getVariable("$IRC::RealName"));

   GuiButton *autoReconnect = (GuiButton *)findControlWithTag(IDIRD_CHK_AUTORECONNECT);
   autoReconnect->m_checked = Console->getBoolVariable("$IRC::AutoReconnect", false);
   autoReconnect->setUpdate();

   GuiButton *showJoinLeave = (GuiButton *)findControlWithTag(IDIRD_CHK_SHOW_JOIN_LEAVE);
   showJoinLeave->m_checked = Console->getBoolVariable("$IRC::ShowJoinLeave", false);
   showJoinLeave->setUpdate();

   GuiComboBox *servers = (GuiComboBox *)findControlWithTag(IDIRD_CBX_SERVERS);
   sprintf(buf, "%s:%s", SimTagDictionary::getString(manager, IDSTR_DEFAULT_IRC_SERVER),
           SimTagDictionary::getString(manager, IDSTR_DEFAULT_IRC_PORT));
   servers->getContentTextList()->addEntryBack(buf);

   const char *server;
   const char *port;
   for (Int32 i = 1; i < IDIRC_SERVER_SLOTS; i++)
   {
      sprintf(buf, "$IRC::Server%d", i);
      server = Console->getVariable(buf);
      sprintf(buf, "$IRC::Port%d", i);
      port = Console->getVariable(buf);
      if (server && *server)
      {
         sprintf(buf, "%s:%s", server, (port && atoi(port)) ? port : "6667");
         servers->getContentTextList()->addEntryBack(buf);
      }
   }

   if (!strlen(Console->getVariable("$IRC::Server")))
      Console->setVariable("$IRC::Server", SimTagDictionary::getString(manager, IDSTR_DEFAULT_IRC_SERVER));
   if (!Console->getIntVariable("$IRC::ServerPort", 0))
   {
      const char *defaultPort = SimTagDictionary::getString(manager, IDSTR_DEFAULT_IRC_PORT);
      Console->setIntVariable("$IRC::ServerPort", atol(defaultPort));
   }

   sprintf(buf, "%s:%d", Console->getVariable("$IRC::Server"), Console->getIntVariable("$IRC::ServerPort", 0));
   servers->getContentTextList()->setSelectedIndex(servers->getContentTextList()->findEntry(buf));
   if (servers->getContentTextList()->getSelectedIndex() != -1)
      servers->setText(buf);
}

// OK (message 0x1adb1): an empty nick or real name posts the "enter your names" error and returns 0; otherwise the
// fields go back to the console variables, and $IRCMsg::NewServer / $IRCMsg::NewPort take the popup's "server:port" (port 6667 when
// it does not parse).  The message then goes on to the responder chain.
//@WRITTEN 0x004c3ae8 GuiIRCConnectControl::onMessage
DWORD GuiIRCConnectControl::onMessage(SimObject *sender, DWORD msg)
{
   char buf[512];

   switch (msg)
   {
      case IDDLG_OK:
      {
      ((TextEdit *)findControlWithTag(IDIRD_EDT_NICKNAME))->getText(buf);
      if (!strlen(buf))
      {
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERR_ENTER_NAME));
         root->onMessage(NULL, IDDLG_ERROR);
         return 0;
      }
      Console->setVariable("$IRC::NickName", buf);

      ((TextEdit *)findControlWithTag(IDIRD_EDT_REALNAME))->getText(buf);
      if (!strlen(buf))
      {
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERR_ENTER_NAME));
         root->onMessage(NULL, IDDLG_ERROR);
         return 0;
      }
      Console->setVariable("$IRC::RealName", buf);

      Console->setBoolVariable("$IRC::AutoReconnect", ((GuiButton *)findControlWithTag(IDIRD_CHK_AUTORECONNECT))->m_checked);
      Console->setBoolVariable("$IRC::ShowJoinLeave", ((GuiButton *)findControlWithTag(IDIRD_CHK_SHOW_JOIN_LEAVE))->m_checked);

      strcpy(buf, ((SimpleText *)findControlWithTag(IDIRD_CBX_SERVERS))->getText());
      char *port = strchr(buf, ':');
      if (port)
      {
         *port = 0;
         port++;
      }
      Console->setVariable("$IRCMsg::NewServer", buf);
      Console->setIntVariable("$IRCMsg::NewPort", parsePort(port) ? atoi(port) : IRCClient::DEFAULT_PORT);
      }
   }
   return Parent::onMessage(sender, msg);
}
}
