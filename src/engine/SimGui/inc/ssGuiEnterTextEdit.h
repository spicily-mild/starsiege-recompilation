#ifndef _SSGUIENTERTEXTEDIT_H_
#define _SSGUIENTERTEXTEDIT_H_

#include "guiTextEdit.h"

namespace SimGui
{

// tag Sete, sizeof 0x45c (GuiTextEdit's: no fields of its own)
// over GuiTextEdit's: slots 5, 7 (destructor, the
// implicit one: no vtable stores, the two GuiTextEdit Resources and SimpleText's three unlocked,
// then Control's), 13 onAdd and 61 onKeyDown.  saveload.gui holds one.
class GuiEnterTextEdit : public GuiTextEdit
{
   typedef GuiTextEdit Parent;
public:
   DECLARE_PERSISTENT(GuiEnterTextEdit);
   GuiEnterTextEdit();
   bool onAdd();
   void onKeyDown(const Event &event);
};

}  // namespace SimGui

#endif
