#ifndef _SSGUIACTIVELIST_H_
#define _SSGUIACTIVELIST_H_

#include "simGuiCtrl.h"

namespace SimGui
{

// tag Gial, sizeof 0x1d4 over Control's 0x1ac: slots 0 read,
// 1 write, 5 (getClass), 7 (destructor, the implicit one: the two vectors,
// then Control's), 11 inspectRead, 12 inspectWrite, 23 addObject and 53 onKeyDown (its Responder
// thunk is the compiler's).  A strip of controls laid end to end, vertically when
// orientation is 1; the arrow keys and Tab move the focus along it.  scramble.gui, spmain.gui and
// tutorial.gui hold one each.
class GuiActiveList : public Control
{
   typedef Control Parent;
public:
   Int32         orientation;   // 1 = children stacked along y, else along x
   Vector<Int32> childStart;    // each child's leading edge
   Vector<Int32> childEnd;      // and its trailing edge
   Int32         m_enumerateList;         // streamed and inspected only

   DECLARE_PERSISTENT(GuiActiveList);
   GuiActiveList();
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);
   SimObject *addObject(SimObject *obj);
   void onKeyDown(const Event &event);
   void placeChild(Control *ctrl);
   void relayout();
   void scrollToChild(SimObject *child);
};

}  // namespace SimGui

#endif
