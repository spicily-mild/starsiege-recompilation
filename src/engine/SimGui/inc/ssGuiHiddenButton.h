#ifndef _SSGUIHIDDENBUTTON_H_
#define _SSGUIHIDDENBUTTON_H_

#include "simGuiActiveCtrl.h"
#include <inspect.h>

namespace SimGui
{

   // Eghb = SimGui::GuiHiddenButton (sizeof 0x1c0).  It is an ActiveCtrl with ONE
   // member of its own, a persisted flag (the original constructor sets the inherited `active` to true and the
   // flag to false).  Its vtable differs from ActiveCtrl's in slots 0 (read), 1 (write), 5 (getClass), 7 (destructor),
   // 11 (inspectRead), 12 (inspectWrite) and 54 (onAction: setConsoleEnabled when the flag is set) only: there is NO onRender override, so it paints as ActiveCtrl does.  The
   // streamed record is three dwords the loader throws away (written as zero) and then the flag, then ActiveCtrl's.
   class GuiHiddenButton : public ActiveCtrl
   {
   public:
      bool m_persistedFlag;          // streamed after three discarded dwords; nothing in the original game reads it
      GuiHiddenButton() { active = true; m_persistedFlag = false; }
      Persistent::Base::Error read(StreamIO &sio, int version, int user);
      Persistent::Base::Error write(StreamIO &sio, int version, int user);
      void inspectRead(Inspect *insp);
      void inspectWrite(Inspect *insp);
      void onAction();
      bool loseFirstResponder() { return true; }                                         // inline (laid out before the $vsn thunks)
      bool becomeFirstResponder() { return false; }
      DECLARE_PERSISTENT(GuiHiddenButton);
   };

}  // namespace SimGui

#endif
