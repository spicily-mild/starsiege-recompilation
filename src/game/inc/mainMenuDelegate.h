#ifndef _SSMAINMENUDELEGATE_H_
#define _SSMAINMENUDELEGATE_H_

//
// mainMenuDelegate.h -- SimGui::MainMenuDelegate, the shell delegate for the
// main menu.  Its members are spread over two translation units here: dlgMainMenu.cpp holds onAdd, preRender and
// onMessage; ssShellScreens.cpp holds onNewContentControl (which the original symbol table calls
// enterMainMenuScreen) and selectMainMenuTab.
//
// original layout, sizeof 0x74 (base SimGui::Delegate, sizeof 0x58, at +0; the delegate adds 0x1c bytes).
// Every accessor of the members in the member functions was read; there is no constructor
// (the original create is operator_new + SimObject/Responder ctors + the two vptr stores, nothing else):
//     Canvas *   canvas          onAdd (findObject("simCanvas") cast); read by onMessage, preRender,
//                                       selectMainMenuTab, startImmediateRecordingPlayback
//     UInt8      m_entered       = 1 by onAdd and onNewContentControl
//     float      m_idleStamp     onAdd / preRender = manager time
//     Point2I    m_cursor        onAdd; preRender compares and updates
//     float      m_recPlayTimeOut  onAdd (a float store of $pref::RecPlayTimeOut)
//     Int32      m_recordingCount  onAdd; preRender gate
// The idle timer is the original one: preRender posts a SimTimeEvent (type 0x400) to the delegate itself
// once the cursor has been still for m_recPlayTimeOut seconds, processEvent handles it with
// startImmediateRecordingPlayback (pushes RecPlayer.gui with $Gui::PlayRecImm set), and RecPlayerDelegate
// (ssRecPlayerDelegate.cpp) runs the rest of the attract sequence.
//
// Persistent tag 'DGmm' (0x6d6d4744; second tag word 0).
//

#include "simGuiDelegate.h"

class SimMessageEvent;

namespace SimGui
{

class MainMenuDelegate : public Delegate
{
private:
   typedef Delegate Parent;
   Canvas *canvas;                                     // stored by onAdd
   bool m_entered;
   SimTime m_idleStamp;                                // when the cursor last moved (or the app/console gate last reset it)
   Point2I m_cursor;                                   // where it was then
   float m_recPlayTimeOut;                             // $pref::RecPlayTimeOut, the idle seconds before the recordings start
   Int32 m_recordingCount;                             // recordings\*.rec files found; 0 disables the idle timer

   bool startImmediateRecordingPlayback();
   bool publishIrcConnectMessage( const SimMessageEvent *event );
   void populateFileList();                            // ssShellScreens.cpp; fills the key-map list, execs the chosen config

public:
   Canvas *getCanvas() { return canvas; }              // setRedbookMusicMode reads it
   void onNewContentControl(Control *oldGui, Control *newGui);
   bool onAdd();
   void preRender();
   bool processEvent(const SimEvent *event);
   DWORD onMessage(SimObject *sender, DWORD msg);
   void selectMainMenuTab(Int32 tab);
   DECLARE_PERSISTENT(MainMenuDelegate);
};


};   // namespace SimGui

#endif
