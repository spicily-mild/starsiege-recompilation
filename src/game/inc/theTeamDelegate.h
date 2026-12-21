#ifndef _SS_THETEAM_DELEGATE_H_
#define _SS_THETEAM_DELEGATE_H_

// SimGui::TheTeamDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of TheTeam.gui, the credits screen showing the team's photographs one at a time.  sizeof 0x70,
// base Delegate, persistent tag 'DGtt'.  The constructor is the compiler's, inline in the
// creation function: the base constructors, the vtable stores and the picture vector's constructor; the destructor
// is the compiler's too.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    onNewContentControl  findTeamPicResources
//    onMessage            stepTeamPictureAndForward
class TheTeamDelegate : public Delegate
{
   typedef Delegate Parent;

   void advanceTeamPictureFrame();

public:
   // Control tag and messages of TheTeam.gui.
   enum
   {
      TagPicture = IDCTR_TEAM_BMP_VIEW,                       // the GuiBitmapCtrl showing the photograph
      MsgNextPicture = IDSTR_NEXT,
      MsgPreviousPicture = IDSTR_PREV
   };

   Canvas *m_canvas;
   Vector<const char *> m_pictures;               // the names of the teamPic*.bmp resources, interned
   Int32 m_index;                                 // the picture shown

   DECLARE_PERSISTENT( TheTeamDelegate );
   bool onAdd();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
