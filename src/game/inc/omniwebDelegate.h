#ifndef _SS_OMNIWEB_DELEGATE_H_
#define _SS_OMNIWEB_DELEGATE_H_

// SimGui::OmniwebDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of the Omniweb screen, the campaign's in-game information network: two views, the scan list with a movie for the selected
// row (the scan-X entries), and the encyclopedia with the text of the selected entry (SimGui::GuiEncyList over the encyclopedia entries).
// RTTI, base Delegate, persistent tag 'DGow'.  The constructor
// is out of line; the destructor is the compiler's.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    onRemove
//    onGainDelegation     enterLoadingScreen (empty)
//    onNewContentControl  enterSaveModeAndBindControls
//    onMessage            handleSaveLoadNavigation (Responder thunk)
class OmniwebDelegate : public Delegate
{
   typedef Delegate Parent;

   void setViewControls( bool scanView );
   void showScanMovie();
   void showEncyclopediaText();

public:
   // Control tags and messages of the Omniweb gui.
   enum
   {
      TagScanTab = IDSTR_SCANNEX,                       // shown with the scan view
      TagEncyclopediaTab = IDSTR_ENCYCLOPEDIA,               // shown with the encyclopedia view
      TagBackButton = IDSTR_EXIT,
      TagScanList = IDOMW_SCANX_LIST,                      // GuiScanXList
      TagEncyclopediaList = IDOMW_ENCY_LIST,              // GuiEncyList
      TagScanMovie = IDOMW_SCANX_VIEW,                     // SmackerCtrl: the movie of the selected scan row
      TagEncyclopediaPanel = IDOMW_ENCY_VIEW,             // shown with the encyclopedia view
      TagEncyclopediaText = IDOMW_ENCY_TEXT_FORMAT,              // TextFormat: the text of the selected entry
      MsgScanTab = TagScanTab,
      MsgEncyclopediaTab = TagEncyclopediaTab,
      MsgBack = TagBackButton,
      MsgScanSelected = TagScanList,
      MsgEncyclopediaSelected = TagEncyclopediaList,
      MsgLeave = IDGUI_SP_MAIN,                         // the screen is left, the campaign has no saved game
      MsgLeaveLoaded = IDGUI_SCRAMBLE                    // ... the campaign has been saved
   };

   enum
   {
      TEXT_PADDING = 5                            // added below the formatted text
   };

   Canvas *m_canvas;

   OmniwebDelegate();
   DECLARE_PERSISTENT( OmniwebDelegate );
   bool onAdd();
   void onRemove();
   void onGainDelegation();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
