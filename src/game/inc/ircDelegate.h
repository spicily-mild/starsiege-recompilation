//
// ircDelegate.h -- SimGui::IRCDelegate, the IRC chat screen's delegate (ssIRCDelegate.cpp).
//
#ifndef _IRCDELEGATE_H_
#define _IRCDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiActiveCtrl.h"
#include "simGuiSimpleText.h"
#include "simGuiScrollCtrl.h"
#include "ssIRCListBox.h"
#include "FearGuiIRCView.h"
#include "ircClient.h"
#include "timer.h"

namespace SimGui
{

class GuiIRCTextEdit;     // the chat line (simGuiPersTags.cpp)

class IRCDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   Timer             m_timer;         // the list refresh pace
   Canvas           *m_canvas;
   Int32             m_channelId;     // the channel the message view shows, -1 for none
   IRCClient        *m_client;        // the chat client
   BYTE              m_dialogDepth;   // dialog depth; the panel controls are live only at zero
   DWORD             m_pendingMsg;    // a message held back while a dialog is open
   GuiScrollCtrl    *m_scroll;
   GuiIRCView       *m_view;
   SimpleText       *m_status;        // the channel caption
   GuiIRCListBox    *m_channels;
   GuiIRCListBox    *m_nicks;
   ActiveCtrl       *m_leaveCtrl;
   ActiveCtrl       *m_privMsgCtrl;
   ActiveCtrl       *m_panelA0;
   ActiveCtrl       *m_panelA4;
   ActiveCtrl       *m_panelA8;
   GuiIRCTextEdit   *m_edit;          // the chat line
   const IRCClient::Message *m_cursor; // the next message of the shown channel to hand to the view

   IRCDelegate();
   ~IRCDelegate();
   DECLARE_PERSISTENT( IRCDelegate );
   bool  processEvent(const SimEvent *event);
   bool  onAdd();
   void  preRender();
   void  onDialogPush(Control *oldTopGui, Control *dialogGui, Int32 message);
   Int32 onDialogPop(Control *dialog, Int32 message);
   void  onNewContentControl(Control *oldGui, Control *newGui);
   void  onKeyDown(const Event &event);
   DWORD onMessage(SimObject *sender, DWORD message);

   bool  handleIrcDialogAction(const SimMessageEvent *event);
   void  bindIrcChatControls(Control *content);
   void  pushDialogByName(const char *name);
   void  setPanelControlsEnabled(bool enabled);
};

}  // namespace SimGui

#endif
