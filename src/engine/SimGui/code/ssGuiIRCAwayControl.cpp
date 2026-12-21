#include "ssGuiIRCDialogs.h"
#include "ssInputBindList.h"
#include "guiTextWrap.h"

#include "ssGuiIRCAwayControl.h"

namespace SimGui
{
// GuiIRCAwayControl::GuiIRCAwayControl: Control's and the vtables; the client
// pointer is left alone.
//@WRITTEN 0x004c16bc GuiIRCAwayControl::GuiIRCAwayControl
GuiIRCAwayControl::GuiIRCAwayControl()
{
}

// GuiIRCAwayControl::~GuiIRCAwayControl: nothing of its own; Control's.
//@WRITTEN 0x004c16d8 GuiIRCAwayControl::~GuiIRCAwayControl
GuiIRCAwayControl::~GuiIRCAwayControl()
{
}

// GuiIRCAwayControl::onWake: bind the IRC client (object 46).  Away:
// buttons YES/NO, prompt string 0x1febb, the message field (0x233c7) hidden.  Otherwise: OK/cancel,
// prompt 0x1fe9f, the message field shown holding string 0x1ffe9.  Control's onWake is not called.
//@WRITTEN 0x004c170c GuiIRCAwayControl::onWake
void GuiIRCAwayControl::onWake()
{
   Control *edit;
   client = IRCClient::find(manager);
   IRCClient::Person *me = client->getMe();
   if (me && (me->flags & IRCClient::PERSON_AWAY))
   {
      ((SimpleText *)findControlWithTag(IDDLG_OK))->setText("YES");
      ((SimpleText *)findControlWithTag(IDDLG_CANCEL))->setText("NO");
      TextWrap *prompt = (TextWrap *)findControlWithTag(IDIRA_WRP_TEXT);
      prompt->setText(SimTagDictionary::getString(manager, IDSTR_QUERY_RETURN));
      edit = findControlWithTag(IDIRA_EDT_AWAY);
      edit->setVisible(false);
   }
   else
   {
      ((SimpleText *)findControlWithTag(IDDLG_OK))->setText("OK");
      ((SimpleText *)findControlWithTag(IDDLG_CANCEL))->setText("CANCEL");
      TextWrap *prompt = (TextWrap *)findControlWithTag(IDIRA_WRP_TEXT);
      prompt->setText(SimTagDictionary::getString(manager, IDSTR_ENTER_AWAY_MESSAGE));
      edit = findControlWithTag(IDIRA_EDT_AWAY);
      edit->setVisible(true);
      ((SimpleText *)edit)->setText(SimTagDictionary::getString(IDSTR_DEFAULT_AWAY_MSG));
   }
}

// GuiIRCAwayControl::onMessage.  0x1adb1 (the first button) while not
// away: the message field's text becomes $IRCMsg::AwayMsg and the message goes on to Responder's;
// an empty message posts string 0x1ffee as $Dlg::Error and 0x1adb4 to the canvas and returns 0.
// Everything else is Responder's.
//@WRITTEN 0x004c184c GuiIRCAwayControl::onMessage
DWORD GuiIRCAwayControl::onMessage(SimObject *sender, DWORD msg)
{
   switch (msg)
   {
      case IDDLG_OK:
      {
         IRCClient::Person *me = client->getMe();
         if (me && !(me->flags & IRCClient::PERSON_AWAY))
         {
            char buf[256];
            ((TextEdit *)findControlWithTag(IDIRA_EDT_AWAY))->getText(buf);
            if (strlen(buf))
               Console->setVariable("$IRCMsg::AwayMsg", buf);
            else
            {
               Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERR_ENTER_AWAY_MSG));
               root->onMessage(NULL, IDDLG_ERROR);
               return 0;
            }
         }
         break;
      }
   }
   return Parent::onMessage(sender, msg);
}
}
