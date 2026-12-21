//
// ssGuiIRCDialogs.h -- the Join Channel dialog's three classes (irc.gui pushes it when the IRC delegate is connected with at most one channel):
//
//   SimGui::GuiIRCChannelFancyList ('Sifl', sizeof 0x390 over GuiFancyList / Responder)
//   SimGui::GuiActiveTextEdit      ('SGat', sizeof 0x47c over GuiTextEdit (the original GuiTextEdit))
//   SimGui::GuiIRCJoinControl      ('Sirj', sizeof 0x2b0 over Control)
//
// The dialog root is the join control; it holds the IRC client, a channel name edit (the active text edit), the channel list (the fancy list,
// inside a GuiFancyScrollList) and the "list all channels" button.  The active text edit tells the list to filter itself half a second after the
// last key press.  The members are defined in SimGui/code/ssGuiIRCDialogs.cpp; the tags are registered at the end of simGuiPersTags.cpp.
//
// GuiIRCChannelFancyList's constructor is defined in simGuiPersTags.cpp beside the scroll wrapper that makes the list.
//
#ifndef _SSGUIIRCDIALOGS_H_
#define _SSGUIIRCDIALOGS_H_

#include <timer.h>
#include <tVector.h>
#include <simResource.h>
#include <g_bitmap.h>
#include <g_font.h>
#include <ssShellControls.h>
#include "guiTextEdit.h"

class IRCClient;
class SimMessageEvent;

namespace SimGui
{

class GuiIRCChannelFancyList : public GuiFancyList
{
   typedef GuiFancyList Parent;
public:
   struct Channel                                 // 8 bytes, new'd by addChannel; the strings belong to the caller
   {
      const char *name;
      const char *topic;
   };

   Resource<GFXBitmap> m_arrowBitmap;                  // onAdd tag 0x27110, the arrow drawn left of the selected channel's name
   Vector<Channel *>   m_channels;                // every channel added
   Vector<Channel *>   m_shown;                   // the ones whose name matches the filter (what the rows show)
   Resource<GFXFont>   m_rowFont;                 // onAdd tag 0x251d5: the row font of an active list
   Resource<GFXFont>   m_selectedFont;                 // onAdd tag 0x251d4: the selected row's font
   Resource<GFXFont>   m_inactiveFont;                 // onAdd tag 0x251d8: the font of an inactive list

   DECLARE_PERSISTENT( GuiIRCChannelFancyList );  // tag 'Sifl'
   GuiIRCChannelFancyList();
   ~GuiIRCChannelFancyList();

   bool onAdd();
   void onRemove();
   void sortEntries();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );

   void        clearChannels();
   void        showMatches( const char *filter );
   void        addChannel( const char *name, const char *topic, bool fOwnsStrings );
   const char *getSelectedChannel();
};

// The channel name edit.  After the last key it waits half a second, then makes the channel list show only the names that contain the text.
class GuiActiveTextEdit : public GuiTextEdit
{
   typedef GuiTextEdit Parent;
public:
   GuiIRCChannelFancyList *m_list;                // associateList
   Timer                   m_timer;               // reset by every key down
   bool                    m_listShown;           // set once the list has been filtered since the last key

   DECLARE_PERSISTENT( GuiActiveTextEdit );       // tag 'SGat'
   GuiActiveTextEdit();
   ~GuiActiveTextEdit();

   void onWake();
   void associateList( GuiIRCChannelFancyList *list );
   void onPreRender();
   void onKeyDown( const Event &event );
};

// The dialog root.
class GuiIRCJoinControl : public Control
{
   typedef Control Parent;
public:
   IRCClient *m_client;                           // onWake: the IRC client object
   char       m_channel[ 256 ];                 // cancel empties it

   DECLARE_PERSISTENT( GuiIRCJoinControl );       // tag 'Sirj'
   GuiIRCJoinControl();
   ~GuiIRCJoinControl();

   void  onWake();
   void  populateChannelList();
   DWORD onMessage( SimObject *sender, DWORD msg );
   bool  onSimMessageEvent( const SimMessageEvent *event );
   bool  processEvent( const SimEvent *event );
};

class GuiButton;
class TextEdit;
class TextWrap;

// Ban list dialog (IRCBan.dlg), pushed from the channel's context.  Root of the dialog: the ban / unban buttons, the address edit and the list of
// the channel's bans (GuiTextList).  onWake asks the IRC client for the current channel's ban list and (for a person picked in the chat) a WHO;
// the controls stay inactive until both answers (IDIRC_BAN_LIST, IDIRC_END_OF_WHO) have arrived.
class GuiIRCBanControl : public Control
{
   typedef Control Parent;
public:
   IRCClient  *m_client;                          // onWake: the IRC client object
   GuiButton  *m_banButton;                       // IDIRB_CTL_BTN_BAN
   GuiButton  *m_unbanButton;                     // IDIRB_CTL_BTN_UNBAN
   GuiTextList *m_banList;                        // IDIRB_CTL_LBX_BAN
   TextEdit   *m_address;                         // IDIRB_CTL_EDT_BAN
   bool        m_banListArrived;                  // the ban list answer came
   bool        m_whoArrived;                      // the WHO answer came

   DECLARE_PERSISTENT( GuiIRCBanControl );        // tag 'Sibc'
   GuiIRCBanControl();
   ~GuiIRCBanControl();

   void  onWake();
   bool  onSimMessageEvent( const SimMessageEvent *event );
   bool  processEvent( const SimEvent *event );
   DWORD onMessage( SimObject *sender, DWORD msg );
};

// Channel properties dialog (IRCChannelProps.dlg): topic, moderated / topic-open / invite-only / hidden / private checks, user limit and password.
// What the person may change depends on the channel role: m_canSetTopic is set for operators, speakers (topic open) and spectators, m_canSetModes
// for operators only.  OK sends the changed /topic and /MODE lines.
class GuiIRCChannelPropsControl : public Control
{
   typedef Control Parent;
public:
   IRCClient *m_client;                           // onWake: the IRC client object
   bool       m_canSetTopic;
   bool       m_canSetModes;

   DECLARE_PERSISTENT( GuiIRCChannelPropsControl );   // tag 'Sicp'
   GuiIRCChannelPropsControl();
   ~GuiIRCChannelPropsControl();

   void  onWake();
   DWORD onMessage( SimObject *sender, DWORD msg );
};

}  // namespace SimGui

#endif
