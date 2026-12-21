#ifndef _SSWAITROOMDELEGATE_H_
#define _SSWAITROOMDELEGATE_H_

//
// SimGui::WaitRoomDelegate -- the waiting room's screen handler.
//
// Why it has to exist.  waitroom.gui loads and renders, its JOIN GAME control is found and its
// onAction fires -- and nothing happens, because Canvas::handleGUIMessage asks
// AbstractTaggedClass::create for "SimGui::WaitroomDelegate", gets NULL, and installs the gui with
// a null delegate. The button's action then travels up the Responder chain to nobody.
//
// The original class exists and its name is confirmed by its own destructor,
// taggedClassDtor_SimGui__WaitRoomDelegate.  The lookup is stricmp (Core/code/persist.CPP:83), so
// "Waitroom" derived from the filename and "WaitRoom" as in the original are the same name.
//
// How a button gets here.  ActiveCtrl::onAction ends
//
//     if(message) Parent::onMessage(this, message);
//
// and waitroom.gui's buttons carry NO console command and NO name, so that is the only path they
// have.  Measured on the running rebuild: JOIN GAME's message id is 130251, which is ALSO its
// control tag 0x1fccb.  The message IS a tag, which is why the original handler resolves controls
// back out of it with findControlWithTag.
//
// What is transcribed here and what is not.  The registration, the field layout, the message
// dispatch and the JOIN GAME arm's decision logic are transcribed.
//
// The JOIN arm is inside onMessage -- NOT in the screen-refresh function, which an
// earlier version of this comment claimed.  Reading its body ruled it out: it drives
// Control::setVisible and is the screen refresh.  The dispatch is 1128 bytes and
// Subtracts its way down to each arm rather than comparing, so the arms had to be traced.
//
// The arm is three refuse-or-proceed gates over a success path that publishes the chosen vehicle
// in the console variable "$client::Vehicle" and then posts ONE event.  It has now been read end
// to end.  Two things in its tail are traps worth carrying forward:
//
//   * it resolves the PlayerManager by the literal id 0x273 = 627, which is PlayerManager's id in
//     the original image only -- this tree's PlayerManagerId is 713.  The transcription calls
//     PlayerManager::get() so the tree's own constant is used.
//   * the event it posts is type 0x456 (initConsoleTargetedEvent), NOT
//     PlayerSelectVehicleEvent 0x457.  Adjacent type codes, identical 0x2c allocation size, and
//     the select-vehicle event was assumed to be on this path.  It is not.
//
// Callees that are located but unrecovered each announce themselves at runtime rather than quietly
// deciding the outcome.
#include <simGuiDelegate.h>
#include <tVector.h>
#include <ssTags.h>

namespace SimGui
{

class GuiChatRecieve;
class GuiTextFormat;

// One line of the wait room's vehicle / weapon / component lists, 0x14 bytes (load builds them,
// appendFormattedTextTags prints them).
struct SSWaitRoomRow
{
   Int32       key;          // the definition's id
   const char *name;         // its display name, from the tag dictionary
   UInt8       allowed;      // the permission byte, cleared when the definition's tech level is above the server's cap
   Int32       techLevel;
   Int32       techMask;
};

// The JOIN / END GAME pair posts the original PlayerReadyEvent (type 0x456; PlayerManager.h)
// through postEventToPeerManager.  The spawn is the server's, from the original 0x44c arm
// (invokeOnMissionStart); this delegate posts nothing else.

// appendEnumTagText's panel: the component table each heading belongs to.
enum WaitRoomPanel
{
   WaitRoomPanelVehicle = 0, WaitRoomPanelWeapon, WaitRoomPanelReactor, WaitRoomPanelEngine, WaitRoomPanelComputer,
   WaitRoomPanelArmor, WaitRoomPanelShield, WaitRoomPanelSensor, WaitRoomPanelSpecial
};

// The server's refusal updatePlayerListEntry reports (forceReturnToShell's code).
enum WaitRoomRefusal
{
   WaitRoomRefusalTeamValue = 1, WaitRoomRefusalBadVehicle, WaitRoomRefusalSpawnLimit, WaitRoomRefusalVehicleNotAllowed
};

// The two members Starsiege adds to SimGui::Delegate, recorded in ssShellScreens.cpp while
// recovering MainMenuDelegate: m_canvas and m_flag.
// reads BOTH -- it does getContentControl on the canvas and tests the byte -- which is what identified
// That function as a WaitRoomDelegate method despite
class WaitRoomDelegate : public Delegate
{
   typedef Delegate Parent;

  public:
   DECLARE_PERSISTENT( WaitRoomDelegate );

   // The original layout (constructor, sizeof 0x8c).  The constructor does not touch m_canvas: onAdd sets it.
   Canvas *m_canvas;
   bool    m_flag;
   bool    m_suicidePosted;
   bool    m_vehicleConfirmOpen;
   bool    m_serverView;    // original ctor 0; refreshDepotPreview calls focusServerView when it is set
   bool    m_confirmed;
   GuiChatRecieve *m_chatReceive;
   GuiTextFormat  *m_text[ 9 ];        // original load creates them

   WaitRoomDelegate();

   // The messages the waiting room's controls send.  Each equals the control's own tag.
   enum
   {
      MsgJoinGame = IDSTR_READY,       // 130251
      MsgEndGame  = IDSTR_CANCEL,
      MsgHidden   = IDSTR_NOT_READY,       // shares JOIN GAME's screen position, normally hidden
      MsgServerView = IDBRD_DELAYED_SHUTDOWN,         // sets m_serverView
      MsgVehicleConfirm = IDSTR_KILL_CUR_VEH,      // the prompt before the vehicle tab's panel is left
      DlgEndGameBlockedTag = IDDLG_BROADCAST,   // END GAME refused: other players are still in the game
   };

   // Control tags the JOIN arm resolves out of the content control, and the two message tags it
   // resolves out of the string table.
   enum
   {
      TagNameField    = IDPIC_CONTROLLER,   // the control the JOIN arm hands to the name check
      TagNameEdit     = IDPIC_PLAYER_NAME,   // the field that actually holds the name -- a sibling of the
                                   //   above, reached through the canvas's content control, not
                                   //   through 0x226c9 itself.  Reading 0x226c9's own value gets
                                   //   an empty string and refuses a perfectly good name.
      TagPlayerPanel  = IDSIC_CONTROLLER,   // GuiServerInfoController, embedded player panel
      TagVehicleList  = IDVCZ_CONTROLLER,   // GuiVehCustController, vehicle list
      DlgErrorTag     = IDDLG_ERROR,   // the dialog every refusal pushes
      MsgPickAVehicle = IDSTR_INVALID_NO_VEHICLE,   // "select a vehicle" -- shown when the list has no selection
      MsgExitPrompt   = IDSTR_EXIT_SIM,   // the tail's "Dlg::Exit" message
      DlgConfirmTag     = IDDLG_CONFIRM, // END GAME's confirmation dialog -- not the error dialog 0x1adb4
      MsgEndGameConfirm = IDSTR_WARN_VEH_UNSAVED, // its prompt, resolved with tagToString
   };

   // The dialog tags and control tags the dialog-pop handler and the tab-focus helpers look up (ssTags.h names the ones it has).
   enum
   {
      DlgKickBanReasonTag = IDDLG_KICK_BAN_CONFIRM,   // the kick / ban reason dialog (its text edit is TagKickBanReasonEdit)
      TagKickBanReasonEdit = IDSTR_REASON,  // the reason text edit
      TagKickPromptText = IDSTR_QUERY_KICK,     // the dialog's prompt control, and the kick wording's string tag
      TagBanPromptText = IDSTR_QUERY_BAN,      // the ban wording
      TagKickBanAcceptButton = IDADM_DIALOG_OK_BUTTON, // the dialog's accept button
      TagKickButtonText = IDSTR_KICK,     // the accept button's label for a kick
      TagBanButtonText = IDSTR_BAN,      // ... and for a ban
      TagConfirmPromptText = IDERD_TXT,   // the confirmation dialog's prompt
      TagDeleteVehicleText = IDSTR_CONFIRM_DELETE_VEH,   // the prompts the confirmation dialog is told apart by
      TagUnsavedVehicleText = IDSTR_WARN_VEH_UNSAVED,
      TagResizedPanel = IDWRT_WINDOW,       // the panel focusFirstMatchingControl resizes (Tribes' fear.strings.h's IDCTG_ZOOM_MODE is a different table)
      TagChatWindow   = IDCRV_WINDOW,  // the chat window the chat receive control fills
      TagGameInfoTab  = IDSTR_TAB_GAME_INFO,   // the GuiTabCtrl
      TagNameButton   = IDSTR_EDIT         // the control made first responder
   };

   void  preRender();
   bool  onAdd();
   DWORD onMessage( SimObject *sender, DWORD msg );
   void  onNewContentControl( Control *oldGui, Control *newGui );
   void  onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message );
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   Int32 findFirstVisibleControlTag();                              // the first of seven tab controls that shows, else the first
   void  focusFirstMatchingControl( Int32 tag );                    // gives the seven tab controls their focus state and lays the screen out for tag
   void  load();                                           // builds the nine text panels from the vehicle / weapon / component tables
   void  load( const char *text );                         // expands a game-info string into the panel at tag 0x22b7a
   void  layoutLabelAndFieldColumns();                     // stacks the nine panels under the holder
   void  appendEnumTagText( Int32 panel, Vector<char> &buf );
   void  appendFormattedTextTags( Vector<char> &buf, SSWaitRoomRow row ); // one list line; the row goes by value (five dwords pushed)
   static int __cdecl compareRows( const void *a, const void *b );

   void  setControlGroupEnabled( bool on );
   void  disableControlsAndNotifyPeer();
   void  focusServerView();                                         // END GAME's way out of the wait room

   //-----------------------------------------------------------------------------------------
   // The client-side refreshes PlayerManager::processEvent calls when a player's record changes (through the
   // PlayerManager's PlayerManager wait-room wrappers).
   // Each finds a few controls of the waiting room's content control by tag and hands each the client id.
   //-----------------------------------------------------------------------------------------
   void populateShellScreenControls( Int32 clientId );    // a player's record changed
   void populateWaitRoomEntry( Int32 clientId );          // a player was added
   void waitRoomShowVehicleForClient( Int32 clientId );
   void removeWaitRoomEntry( Int32 clientId );            // a player was removed
   void clearWaitRoomServerInfo();                        // the server info text is cleared
   void focusControlByTag( Int32 tag );                   // a GuiTabCtrl of the content control gets onAction and the focus
   void updatePlayerListEntry( SimObjectId clientId, Int32 code );   // the player panel row, and the refusal dialog for code 1..4
   void toggleStaticsGhosted();                           // the JOIN GAME / END GAME / loading-display refresh
};


}  // namespace SimGui

#endif
