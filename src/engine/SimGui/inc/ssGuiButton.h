#ifndef _SSGUIBUTTON_H_
#define _SSGUIBUTTON_H_

#include "guiButton.h"

namespace SimGui
{

// The button of the "insert the second CD" dialog (sizeof 0x41c: GuiButton's, implicit constructor).
class Gui2ndCDButton : public GuiButton
{
public:
   DECLARE_PERSISTENT( Gui2ndCDButton );
   void onAction();
};

}  // namespace SimGui

#endif
