
#include "ssGuiEnterTextEdit.h"

namespace SimGui
{
// GuiEnterTextEdit::GuiEnterTextEdit: GuiTextEdit's, then the vtables.
//@WRITTEN 0x004c14a0 GuiEnterTextEdit::GuiEnterTextEdit
GuiEnterTextEdit::GuiEnterTextEdit()
{
}

// GuiEnterTextEdit::onAdd: GuiTextEdit's, and on success a 20-character
// limit (TextEdit::maxStrLen).
//@WRITTEN 0x004c14bc GuiEnterTextEdit::onAdd
bool GuiEnterTextEdit::onAdd()
{
   if (!Parent::onAdd())
      return false;
   maxStrLen = 20;
   return true;
}

// GuiEnterTextEdit::onKeyDown (slot 61): GuiTextEdit's, then on Enter (DIK_RETURN
// 0x1c) the control's own tag sent as a message from itself through the responder chain.
//@WRITTEN 0x004c14dc GuiEnterTextEdit::onKeyDown
void GuiEnterTextEdit::onKeyDown(const Event &event)
{
   Parent::onKeyDown(event);
   if (event.diKeyCode == 0x1c)
      onMessage(this, getTag());
}
}
