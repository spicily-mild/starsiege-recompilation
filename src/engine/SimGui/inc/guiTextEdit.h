//
// guiTextEdit.h -- SimGui::GuiTextEdit, the original GuiTextEdit (tag 'ESte', sizeof 0x45c over TextEdit's 0x43c).  It was declared in
// SimGui/code/simGuiPersTags.cpp; it is moved here so that SimGui::GuiActiveTextEdit (ssGuiIRCDialogs.h) can derive it.  The members are defined
// in simGuiPersTags.cpp (see its //@WRITTEN markers).
//
#ifndef _SSGUITEXTEDIT_H_
#define _SSGUITEXTEDIT_H_

#include <simResource.h>
#include <g_font.h>
#include <g_barray.h>
#include <g_surfac.h>
#include "simGuiTextEdit.h"

namespace SimGui
{

// PK0123: the members are the original layout (GuiTextEdit, sizeof 0x45c over
// TextEdit's 0x43c; the destructor unlocks the second then the first).
// Vtable against TextEdit's overrides slots 5, 7, 13 (onAdd), 30
// (onRender), 60 (onKeyUp), 61 (onKeyDown), 62 (loseFirstResponder) and appends 70
// (onMouseEnter, Responder's).  Slots 0/1 are TextEdit's: it adds nothing to the stream.
class GuiTextEdit : public TextEdit
{
public:
   Resource<GFXFont>        m_font;
   Resource<GFXBitmapArray> m_bma;
   Int32  m_borderColour, m_activeBorderColour, m_focusBorderColour, m_fillColour;   // the constructor's 0xf2, 0xee, 0xec, 0xf4
   UInt32 m_focusLostMessage;                        // message sent when focus is lost
   char   m_lastKeyDown;                // DirectInput code of the last key down; signed char: original HudDlgChat::onKeyDown reads it with movsx

   DECLARE_PERSISTENT(GuiTextEdit);

   GuiTextEdit();
   void setColors(Int32 borderColour, Int32 activeBorderColour, Int32 focusBorderColour, Int32 fillColour);
   bool loseFirstResponder();
   void onMouseEnter(const Event &event);
   void onKeyUp(const Event &event);
   void onKeyDown(const Event &event);
   void loadBitmapArray(Int32 tag);
   bool onAdd();                      // out of line as in the original

   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
};

};

#endif
