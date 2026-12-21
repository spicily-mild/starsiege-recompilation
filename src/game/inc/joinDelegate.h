//
// ssJoinDelegate.h -- SimGui::JoinDelegate, the Starsiege server-browser ("Join") screen's delegate (ssJoinDelegate.cpp).
// RTTI, sizeof 0x150, persistent tag 'DGjo'.  ESCSDelegate's game-info handlers
// hand each answered server's record to addServerToAddressBook.
//
#ifndef _SSJOINDELEGATE_H_
#define _SSJOINDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssServerPhoneLists.h"
#include "addressBook.h"

namespace SimGui
{

class JoinDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   Canvas      *m_canvas;
   Int32        m_browseMode;
   AddressBook  m_addressBook;
   Int32        m_editEntry;
   bool         m_promptShown;
   bool         m_passwordRequired;
   bool         m_serverClosed;
   UInt8        spacerAfterServerClosed;
   ESCSDelegate::GameInfo m_selected;

   JoinDelegate();
   DECLARE_PERSISTENT( JoinDelegate );
   bool onAdd();
   void onRemove();
   void preRender();
   void onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );   // Responder::onMessage's override
   void refreshPhoneList();
   bool setClientConnectToFromSelection();
   void updateGameInfoFromSelection();
   void setAddressDialogMode( Control *dialog );

   void populateConnectionTypeList();
   void addSelectedServerToAddressBook( bool setMode, Int32 mode );
   void pollMasterServers();
   void refreshServerList();
   void handleJoinServerPrompt();
   void deleteSelectedEntry();
   void addServerToAddressBook( ESCSDelegate::GameInfo *rec );
   void saveSelectedConnectionType();
   void buildConnectAddressFromDialog( Control *dialog );
   Int32 onDialogPop( Control *dialog, Int32 message);
};

};

#endif
