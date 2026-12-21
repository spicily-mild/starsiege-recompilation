#include "ssGuiIRCDialogs.h"
#include "console.h"

#include "ssGuiShutDownNotify.h"

namespace SimGui
{
// GuiShutDownNotifyController::onWake: the entry panel.  Control's onWake
// is not called.
//@WRITTEN 0x00508960 GuiShutDownNotifyController::onWake
void GuiShutDownNotifyController::onWake()
{
   showPanel(IDBRD_QUERY_PANEL);
}

// of the two panels (0x223bf the notice, 0x223be the entry), show the one tagged and
// hide the other.  In 1.003 neither lookup was null-checked (the guard below is ours).
//@WRITTEN 0x0050896c GuiShutDownNotifyController::showPanel
void GuiShutDownNotifyController::showPanel(DWORD tag)
{
   DWORD tags[2] = { IDBRD_NOTIFY_PANEL, IDBRD_QUERY_PANEL };
   for (int i = 0; i < 2; i++)
   {
      Control *ctrl = findControlWithTag(tags[i]);
      if (ctrl)   // stable build: defensive guard; the 1.003 code did not test the lookup (a missing panel in a skin would crash here)
         ctrl->setVisible(tags[i] == tag);
#line 26
   }
}

// GuiShutDownNotifyController::onMessage.  On 0x2338c (the entry's OK):
// the text of the GuiTextEdit tagged 0x2338b; when it holds anything but white space it goes to a
// console messageBox, the notice panel is shown and a message event carrying 0 is posted to this
// control two seconds on; when it is blank, $Dlg::Error takes string 0x1fe73 and the canvas gets
// 0x1adb4 (the error dialog).  Every message then goes to Responder's.
//@WRITTEN 0x005089c0 GuiShutDownNotifyController::onMessage
DWORD GuiShutDownNotifyController::onMessage(SimObject *sender, DWORD msg)
{
   if (msg == IDKSC_BTN_OK)
   {
      char buf[256];
      GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>(findControlWithTag(IDKSC_EDT_MSG));
      if (!edit)   // stable build: missing entry control (null or not a GuiTextEdit): no message, as a blank entry
         buf[0] = 0;
      else
         edit->getText(buf);
#line 42
      int  len      = strlen(buf);
      bool nonBlank = len != 0;
      if (nonBlank)
      {
         nonBlank = false;
         for (int i = 0; i < len; i++)
            if (!isspace(buf[i]))
            {
               nonBlank = true;
               break;
            }
      }
      if (nonBlank)
      {
         Console->evaluatef("messageBox(0, \"%s\", true);", buf);
         showPanel(IDBRD_NOTIFY_PANEL);
         SimMessageEvent::post(this, manager->getCurrentTime() + 2.0f, 0);
      }
      else
      {
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_ERROR_NO_MESSAGE));
         root->onMessage(NULL, IDDLG_ERROR);
      }
   }
   return Parent::onMessage(sender, msg);
}

// GuiShutDownNotifyController::processEvent: a message event carrying 0
// (the one onMessage posts) is answered as message 0x223c0 from itself; anything else is Control's.
//@WRITTEN 0x00508b50 GuiShutDownNotifyController::processEvent
bool GuiShutDownNotifyController::processEvent(const SimEvent *event)
{
   switch (event->type)
   {
      case SimMessageEventType:
      {
         const SimMessageEvent *messageEvent = (const SimMessageEvent *)event;
         if (messageEvent->message == 0)
         {
            onMessage(this, IDBRD_DELAYED_SHUTDOWN);
            return true;
         }
         break;
      }
   }
   return Parent::processEvent(event);
}
}
