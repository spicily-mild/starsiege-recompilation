//
// profileDelegate.h -- SimGui::ProfileDelegate, the campaign screen's delegate (ssCampaignScreen.cpp).
//
#ifndef _PROFILEDELEGATE_H_
#define _PROFILEDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include <ssTags.h>

namespace SimGui
{

class ProfileDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Control tags of the screen's .gui.
   enum
   {
      TagFacePreview = IDPPF_CTRL_BTN_FACE,                   // GuiButton: the chosen face
      TagLogoPreview = IDPPF_CTRL_BTN_LOGO,                   // GuiButton: the chosen squad logo
      TagCampaignCombo = IDPPF_CTRL_CBX_CAMPAIGN,                 // GuiComboBox: campaign\ directories
      TagNameEdit = IDPPF_CTRL_EDIT_NAME,
      TagSquadNameEdit = IDPPF_CTRL_EDIT_SQUAD,
      TagStartNewGame = IDPPF_CTRL_BTN_DONE,
      TagFacePicker = IDPPF_CTRL_PACK_FACE,                    // GuiProfilePack over the faces directory
      TagLogoPicker = IDPPF_CTRL_PACK_LOGO,                    // GuiProfilePack over the logos directory
      TagFaceTab = IDPPF_CTRL_SCROLL_FACE,
      TagLogoTab = IDPPF_CTRL_SCROLL_LOGO
   };

   Canvas *m_canvas;

   ProfileDelegate();
   ~ProfileDelegate();
   DECLARE_PERSISTENT( ProfileDelegate );
   bool onAdd();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );

   void selectCampaignScreenTab( DWORD tag );
};

}  // namespace SimGui

#endif
