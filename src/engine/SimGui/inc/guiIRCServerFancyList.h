#ifndef _SSGUIOPTIONCONTROLS_H_
#define _SSGUIOPTIONCONTROLS_H_

//------------------------------------------------------------------------------------------------
// The Options screen's Starsiege controls that the OptionsDelegate reaches by tag.
//
// SimGui::GuiIRCServerFancyList -- the original class of that name (renamed from the stand-in SSIrcServerFancyList;
// sizeof 0x380, ctor constructIrcListView), the IRC
// SERVER LIST, tag 0x2316a.  It is in NO .gui: GuiIRCServerScrollList ('Sssl', Options.gui) creates
// it in its slot-44 onWake (createIrcListView).  Only what the Options screen reads and
// writes is carried: the entry vector, the selection, the two columns and the sort pair, and drawEntry
// (the rows' text).  Its mouse handling is the base's, and it derives the tree's SimpleText as the original one derives SimpleText
// (initListRowText calls the SimpleText).
//
// Layout: the original one.  The base is SimGui::GuiFancyList (sizeof 0x360, inc/ssShellControls.h),
// which supplies the selection, rows, columns, sort pair and preference prefix at their original offsets.  This class
// adds the 0x20 bytes constructIrcListView and the destructor touch: Resource<GFXBitmap>,
// the entry Vector (count, array) and three Resource<GFXBitmap> members.
//------------------------------------------------------------------------------------------------

#include "ssShellControls.h"
#include "tVector.h"

namespace SimGui
{

class GuiIRCServerFancyList : public GuiFancyList
{
   typedef GuiFancyList Parent;

public:
   DECLARE_PERSISTENT( GuiIRCServerFancyList );           // tag 'Ssfl' (static init, after 'Sicp')
   struct IRCServer                      // the 8-byte heap record addIrcServerEntry allocates
   {
      char *name;                        // [0]  server
      char *port;                        // [1]  description / port ("6667" when empty)
   };
   typedef GuiFancyListColumn Column;    // 0x68-byte stride, owned by GuiFancyList

   Resource<GFXBitmap> m_arrowBitmap;         // onAdd loads tag 0x27110
   Vector<IRCServer *> m_entries;
   Resource<GFXFont>   m_rowFont;        // onAdd loads tag 0x251d5: the unselected row of an active list (drawEntry draws text with it)
   Resource<GFXFont>   m_selectedFont;        // tag 0x251d4: the selected row
   Resource<GFXFont>   m_inactiveFont;        // tag 0x251d8: an inactive list; ~GuiIRCServerFancyList unlocks 37c, 378, 374, the vector, 360

   GuiIRCServerFancyList();
   ~GuiIRCServerFancyList();

   bool onAdd();
   void onRemove();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
   void onKeyDown( const Event &event );

   void   clearEntries();
   void   addEntry( const char *in_name, const char *in_port );
   void   sortEntries();
   void   selectByName( const char *in_name );
   IRCServer *getSelected();
   IRCServer *getEntryAt( Int32 in_index );
   Int32  getSelectedIndex();
   void   setSelectedIndex( Int32 in_index );
   Int32  getEntryCount();
   void   removeSelectedEntry();
};

// The original sizeof is 0x380 (the new in createIrcListView).

}  // namespace SimGui

// Entry points into the stand-ins declared inside SimGui/code/simGuiPersTags.cpp (the same pattern
// as ss_gui_bitmap_load): each returns false when the control is not of that class.
//   GTcl  SimGui::GuiTabCtrl -- the dynamic_cast target
//   ESyn  the yes/no button's state byte, GuiYNButton::m_state
//   ESte  GuiTextEdit::m_focusLostMessage = the edit's own tag (loadPacketRateSetting)

#endif
