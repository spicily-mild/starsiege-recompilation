#include "ssInputBindList.h"
#include <dinput.h>

#include "ssGuiIRCTextEdit.h"

namespace SimGui
{
// GuiIRCTextEdit::GuiIRCTextEdit: GuiTextEdit's, no history kept, position -1, the
// vector (block 5).
//@WRITTEN 0x004c5a2c GuiIRCTextEdit::GuiIRCTextEdit
GuiIRCTextEdit::GuiIRCTextEdit()
   : maxHistory(0), historyPos(-1), history(5)
{
}

// GuiIRCTextEdit::~GuiIRCTextEdit: nothing of its own; the history's strings are not
// deleted.
//@WRITTEN 0x004c5a64 GuiIRCTextEdit::~GuiIRCTextEdit
GuiIRCTextEdit::~GuiIRCTextEdit()
{
}

// GuiIRCTextEdit::onKeyDown.  Escape empties the line; Enter, when history
// is kept, sends the control's tag from itself through the responder chain; Up and Down step
// through the history (Down past the newest gives an empty line).  Any other key is remembered and
// goes to TextEdit's (not GuiTextEdit's, and not up the chain).
//@WRITTEN 0x004c5b3c GuiIRCTextEdit::onKeyDown
void GuiIRCTextEdit::onKeyDown(const Event &event)
{
   switch (event.diKeyCode)
   {
      case DIK_UP:
         if (historyPos > 0)
         {
            setText(history[--historyPos]->c_str());
         }
         return;
      case DIK_DOWN:
         if (historyPos < history.size())
         {
            historyPos++;
            setText(historyPos < history.size() ? history[historyPos]->c_str() : "");
         }
         return;
      case DIK_ESCAPE:
         setText("");
         return;
      case DIK_RETURN:
         if (maxHistory)
            onMessage(this, getTag());
         return;
      default:
         m_lastKeyDown = event.diKeyCode;
         setUpdate();
         TextEdit::onKeyDown(event);
   }
}

// a copy of the line appended to the history and the position set past it; beyond
// maxHistory lines the oldest is deleted and dropped.
//@WRITTEN 0x004c5c40 GuiIRCTextEdit::addHistory
void GuiIRCTextEdit::addHistory(const char *line)
{
   if (!line)
      return;
   history.push_back(new String(line));
   historyPos = history.size();
   if (historyPos > maxHistory)
   {
      delete history[0];
      history.erase(0);
      historyPos--;
   }
}

// GuiIRCTextEdit::inspectRead: TextEdit's, then the history
// length under tag 0x62269; a value 0..25 is kept and the history emptied.
//@WRITTEN 0x004c5d38 GuiIRCTextEdit::inspectRead
void GuiIRCTextEdit::inspectRead(Inspect *insp)
{
   TextEdit::inspectRead(insp);
   Int32 n;
   insp->read(IDITG_HISTORY_SIZE, n);
   if (n >= 0 && n <= 25)
   {
      maxHistory = n;
      history.clear();
   }
}

// GuiIRCTextEdit::inspectWrite: TextEdit's, then the history
// length under tag 0x62269.
//@WRITTEN 0x004c5d84 GuiIRCTextEdit::inspectWrite
void GuiIRCTextEdit::inspectWrite(Inspect *insp)
{
   TextEdit::inspectWrite(insp);
   insp->write(IDITG_HISTORY_SIZE, (Int32)maxHistory);
}

// GuiIRCTextEdit::read: one byte, the history emptied, the byte kept as the
// history length when it is 0..25, then TextEdit's.
//@WRITTEN 0x004c5dc4 GuiIRCTextEdit::read
Persistent::Base::Error GuiIRCTextEdit::read(StreamIO &sio, int version, int user)
{
   signed char n;
   sio.read(1, &n);
   history.clear();
   if ((Int32)n >= 0 && (Int32)n <= 25)
      maxHistory = n;
   return TextEdit::read(sio, version, user);
}

// GuiIRCTextEdit::write: the history length as one byte, then TextEdit's write.
//@WRITTEN 0x004c5e1c GuiIRCTextEdit::write
Persistent::Base::Error GuiIRCTextEdit::write(StreamIO &sio, int version, int user)
{
   sio.write(1, &maxHistory);
   return TextEdit::write(sio, version, user);
}
}
