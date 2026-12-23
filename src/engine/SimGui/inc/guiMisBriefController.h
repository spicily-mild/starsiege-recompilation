//
// guiMisBriefController.h -- SimGui::GuiMisBriefController ('GCmb'), the control of the campaign's mission briefing screen (scramble.gui).
// RTTI, constructor, destructor (implicit), base Control (0x1ac).
//
// The screen has two pages inside one scroll area.  The BRIEFING page (IDSPB_BRIEFING_SC_VIEW) shows the mission's campaign, name, planet,
// location and date, the long description text and the mission's media: a Smacker movie (a name ending in .smk, shown by the SmackerCtrl
// IDSPB_SMK_VIEW) or a bitmap (IDSPB_BMP_VIEW), with an optional voice file played through the sound manager.  The OBJECTIVES page
// (IDSPB_OBJ_LIST_SC_VIEW) lists the active primary and secondary objectives (a GuiTextWrap each, built by buildObjectiveControls) and, when the
// mission has more than one drop point, a list of GuiButton / GuiTextWrap pairs to pick the entry point.  The button messages reach onMessage.
//
// Virtual overrides ( against Control's): 0 read, 1 write, 5 getClass, 7 destructor,
// 13 onAdd, 14 onRemove, 39 setVisible, 44 onWake, and the Responder::onMessage override Borland appends to the
// primary table (53).
//
#ifndef _SSGUIMISBRIEFCONTROLLER_H_
#define _SSGUIMISBRIEFCONTROLLER_H_

#include <simGuiCtrl.h>
#include <soundFX.h>
#include <ssTags.h>


// Messages onMessage handles besides the control messages above.


namespace SimGui
{

class GuiMisBriefController : public Control
{
   typedef Control Parent;

public:
   SFX_HANDLE m_voiceHandle;                      // the briefing voice the sound manager is playing, 0 when none (ctor 0)

   GuiMisBriefController();
   bool onAdd();
   void onRemove();
   void setVisible( bool visState );
   void onWake();
   DWORD onMessage( SimObject *sender, DWORD msg );

   void loadMissionFields();                      // the mission's text into the briefing page's controls
   void buildObjectiveControls();
   void showMissionBriefing();
   void showObjectives();
   void showObjectiveImage( Int32 index );
   void setSelectedDropPoint( Int32 index );
   void focusDropPointEntry( Int32 index );

   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   DECLARE_PERSISTENT( GuiMisBriefController );
};


}

#endif
