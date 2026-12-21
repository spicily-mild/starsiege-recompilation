#ifndef _SSGUIIRCTEXTEDIT_H_
#define _SSGUIIRCTEXTEDIT_H_

#include "guiTextEdit.h"
#include "tString.h"

namespace SimGui
{

// tag SGit, sizeof 0x470 over GuiTextEdit's 0x45c: slots 0 read,
// 1 write, 5, 7 (destructor: the history vector -- not its
// strings -- then GuiTextEdit's members and Control's), 11 inspectRead, 12 inspectWrite and 61
// onKeyDown.  The IRC chat line: Up and Down walk a history of up to 25 lines, Escape clears it,
// Enter sends the control's tag when history is kept.  irc.gui holds one.
class GuiIRCTextEdit : public GuiTextEdit
{
   typedef GuiTextEdit Parent;
public:
   signed char      maxHistory;   // 0..25; 0 = Enter does nothing
   signed char      historyPos;   // ctor -1
   Vector<String *> history;

   DECLARE_PERSISTENT(GuiIRCTextEdit);
   GuiIRCTextEdit();
   ~GuiIRCTextEdit();
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);
   void onKeyDown(const Event &event);
   void addHistory(const char *line);
};

}  // namespace SimGui

#endif
