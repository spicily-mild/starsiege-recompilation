//
// ssIRCListBox.h -- SimGui::GuiIRCListBox ('SGil', 0x334 bytes), the channel / nickname list
// of the IRC chat screen, and its two subclasses GuiIRCChannelListBox ('Sicl') and GuiIRCPeopleListBox
// ('Sipl').  Three row vectors ride beside GuiTextList's entries (an icon tag, an overlay tag and a flag word per
// row); the list kind is 1 on the nickname list and 2 on the channel list (IRCDelegate sets it).
//
// Virtuals: the base overrides slot 5 (getClassRep), 7 (destructor) and 30 (onRender) and
// Responder::onRightMouseDown, slot 70 (its $vsn thunk: hands
// the event to onMouseDown).  Neither subclass overrides anything else; each adds its own slot 71, handleIrcListClick (the base
// table ends at slot 70, so the two slots are unrelated virtuals): the people list's and the channel list's differ.
//
#ifndef _SSIRCLISTBOX_H_
#define _SSIRCLISTBOX_H_

#include "ssShellControls.h"

namespace SimGui
{

class GuiIRCListBox : public GuiTextList
{
   typedef GuiTextList Parent;
public:
   Int32          m_listKind;       // 1 on the nickname list, 2 on the channel list
   Vector<int>    m_rowIcons;       // bitmap tag drawn at the left of the row (0 = none)
   Vector<int>    m_rowOverlays;    // second bitmap tag drawn beside it (0 = none)
   Vector<DWORD>  m_rowFlags;       // per-row flag word (the people list's IRC state bits)

   DECLARE_PERSISTENT( GuiIRCListBox );
   GuiIRCListBox();
   ~GuiIRCListBox();

   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void onRightMouseDown( const Event &event );

   void setListKind(Int32 kind);
   void addListRowWithData(const char *text, int icon, int overlay, DWORD flags);
   void clearEntries();
};


// 'Sicl': the right-click menu of a channel row.
class GuiIRCChannelListBox : public GuiIRCListBox
{
   typedef GuiIRCListBox Parent;
public:
   DECLARE_PERSISTENT( GuiIRCChannelListBox );
   void onRightMouseUp( const Event &event );
};

// 'Sipl': the right-click menu of a nickname row.
class GuiIRCPeopleListBox : public GuiIRCListBox
{
   typedef GuiIRCListBox Parent;
public:
   DECLARE_PERSISTENT( GuiIRCPeopleListBox );
   void onRightMouseUp( const Event &event );
};


};

#endif
