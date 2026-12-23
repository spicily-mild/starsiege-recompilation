#ifndef _SS_DEBRIEF_DELEGATE_H_
#define _SS_DEBRIEF_DELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "soundFX.h"
#include "ssVehicleQuotaRecord.h"
#include "ssTags.h"

class SSCampaignRoster;
class CampaignState;

namespace SimGui
{

// SimGui::DebriefDelegate -- the delegate of the campaign's mission debriefing screen (Debrief.gui: "MISSION FAILED" or the success
// text, the objectives, the statistics and the salvage the squad brings home).  sizeof 0x6a54, vtable
// (Responder), base Delegate, persistent tag 'DGdb' (static init).
//
// Virtuals this class overrides (slot / offset):
//    getClass
//    destructor
//    onAdd
//    onRemove
//    preRender            refreshDepotPreview
//    onNewContentControl  buildDebriefScreenControls
//    onMessage            handleCampaignScreenTransition
class DebriefDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // The messages the screen's buttons send (a button's message is a tag of its own).
   enum
   {
      MsgToMainMenu = IDDBF_BTN_QUIT,                    // leave: flush the briefing and send the canvas to the main menu
      MsgContinue = IDDBF_BTN_CONTINUE,                      // accept the result: advance the campaign to the next mission
      MsgRetry = IDDBF_BTN_REPLAY                          // replay the mission from the copy of the campaign made before it
   };

   Canvas *m_canvas;
   bool m_missionSucceeded;                       // missionObjStatus() answered ALL_COMPLETED
   SFX_HANDLE m_soundHandle;                      // the success sound, 0 when none is playing
   SaveGame::Inventory m_squadTaken;             // what the squad's new vehicles took out of the stock
   SaveGame::Inventory m_recoveredPilots;        // the pilot records the mission added (quotaFlags only)
   SaveGame::Inventory m_gainedNewType;          // the mission's gain of the kinds the squad did not own before
   SaveGame::Inventory m_gainedKnownType;        // the mission's gain of the kinds the squad already owned
   SaveGame::Inventory m_stockTotal;             // the campaign's inventory plus its alternate inventory

   DebriefDelegate();
   DECLARE_PERSISTENT( DebriefDelegate );
   bool onAdd();
   void onRemove();
   void preRender();
   DWORD onMessage( SimObject *sender, DWORD msg );

   void onNewContentControl( Control *oldGui, Control *newGui );

   void resolveVehicleDefsForLoadout();

private:
   // The report's control makers, used by onNewContentControl alone.
   void createTextWrapControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent );
   void createSimpleTextControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent, Int32 alignment );
   void createAndAddControl( Point2I *position, Point2I *extent, Control *list );
   void createTextFormatControl( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent );
   void createAndAddTextLabel( Int32 fontTag, const char *text, Control *list, Point2I *position, Point2I *extent );
};


} // namespace SimGui


// The score the pilot had is brought up to date.

#endif
