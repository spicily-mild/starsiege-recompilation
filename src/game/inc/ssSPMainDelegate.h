#ifndef _SS_SPMAIN_DELEGATE_H_
#define _SS_SPMAIN_DELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simResource.h"
#include <g_pal.h>
#include <ssTags.h>

namespace SimGui
{

// SimGui::SPMainDelegate -- the delegate of the campaign's single-player main screen (SPMain.gui: pilot portrait, squad roster,
// Squad statistics, the briefing and start buttons).  sizeof 0x70,
// base Delegate, persistent tag 'DGss'.  The destructor is the compiler's own, it only
// releases the palette.
//
// SimGui::ScrambleDelegate (below) derives from it and differs only by its vtable pair and the m_scramble flag the constructor sets.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    preRender            reloadHudButtonBitmapsOnResize
//    onLoseDelegation     clearCanvasHelpControl
//    onGainDelegation     enterLoadingScreen
//    onDialogPush         selectCampaignBitmapForMission
//    onDialogPop          handleExitDialogAction
//    onNewContentControl  buildCampaignScreenControls
//    onMessage            handleSinglePlayerMenuAction
class SPMainDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Control tags of SPMain.gui, and the messages its buttons send (a button's message is a tag of its own).
   enum
   {
      TagStatisticsPanel = IDSPS_CONTROLLER,               // Squad statistics (the panel the sliding tab uncovers)
      TagBriefingPanel = IDSPB_CONTROLLER,                 // the briefing panel
      TagStartLabel = IDSPC_BTN_ENGAGE,                    // the start button
      TagBriefingLabel = IDSPC_BTN_SQUAD,                 // the briefing button
      TagSlidingTab = IDBMP_SP_BAR,                    // the tab preRender slides
      TagStatisticsAction = IDSMC_PLAYER_HEAD,              // the control the statistics message presses
      TagHelpText = IDSPC_FRMT_HELP,                      // the text format the help control writes into
      TagMissionDescription = IDSPB_SHORT_DESC,            // the mission's one-line description
      TagSquadName = IDSPC_TEXT_SQUAD,
      TagPilotName = IDSPC_WRAP_NAME,
      TagPilotRank = IDSPC_TEXT_REP,
      TagTechLevel = IDSPC_TEXT_TECH_CLEARANCE
   };
   enum
   {
      MsgPilot = IDSPT_PLAYER,                         // the pilot portrait: the statistics panel
      MsgSquad = IDSPT_SQUAD,                         // the squad logo: the statistics panel, the sibling buttons told 3
      MsgBriefing = IDSPT_BRIEFING,                      // Briefing
      MsgStart = IDSPC_BTN_ENGAGE,                         // Start
      MsgBackToShell = IDGUI_MAIN_MENU,                   // leave the screen: the main menu, or the exit dialog of a live campaign
      MsgShellMusicOff = IDGUI_OMNIWEB,
      MsgLoadGameCancelled = IDSTR_SAVE_GAME              // the load-game dialog was dismissed
   };

   Int32 m_slideState;                            // 0 at rest, 1 the tab slides in, 2 it slides out
   float m_lastTime;                              // the time of the last slide step
   Resource<GFXPalette> m_palette;                // the screen's palette (loaded in buildCampaignScreenControls)
   Canvas *m_canvas;
   Int32 m_selectedTag;                           // the panel on show: TagBriefingPanel or TagStatisticsPanel
   bool m_scramble;                               // set by ScrambleDelegate's constructor

   SPMainDelegate();
   DECLARE_PERSISTENT( SPMainDelegate );
   bool onAdd();
   void preRender();
   void onLoseDelegation();
   void onGainDelegation();
   void onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message );
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );

   void applyValueToTaggedControls( Int32 tag );
   void resetLoadingScreenState();
   void reloadVehicleDefIfChanged();
   void loadVehicleDefWithInventory( const char *oldPlanet, const char *newPlanet );   // (492 B, ABSENT: next work)
   void loadMainMenu();
};

// SimGui::ScrambleDelegate -- Scramble.gui, the same screen for a scramble mission.
// (Responder), persistent tag 'DGsb'.
class ScrambleDelegate : public SPMainDelegate
{
   typedef SPMainDelegate Parent;

public:
   ScrambleDelegate() { m_scramble = true; }
   DECLARE_PERSISTENT( ScrambleDelegate );
};

} // namespace SimGui

#endif
