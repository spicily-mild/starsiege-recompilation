//--------------------------------------------------------------------------------------------
// Two small GUI control methods from the 0x0050xxxx cluster, which holds 99 uncovered functions
// under 80 bytes and is plainly one subsystem: onAdd, onAction, onRender, setFont, onKeyRepeat,
// onMouseDown, inspectRead/inspectWrite, several of them repeating across sibling classes.
//
//    onAction   24 bytes
//    onKeyRepeat   40 bytes
//
// Call targets, by what they do:
//
//    ActionCoordinator::setConsoleEnabled   84 bytes   static, argument in AL
//    OnAction             132 bytes   the base implementation
//    RewrapTextOnChange   200 bytes   a method on this
//    OnMessage             24 bytes   reached through a secondary thunk
//--------------------------------------------------------------------------------------------


#include "ssInputBindList.h"
#include "ssGuiHiddenButton.h"
#include "ssActionCoordinator.h"

//--------------------------------------------------------------------------------------------
// GuiHiddenButton::onAction (vtable slot 54, ActiveCtrl's overridden).
// a byte compare against zero and a branch -- a plain `if` on m_persistedFlag, not a switch: the
// test is a compare, and a subtract and branch would mean a switch.
//
// a load of 1 immediately before the call is the argument, not a return value: the static
// ActionCoordinator::setConsoleEnabled takes its bool in AL, which also destroys `this`, so the
// compiler can only do it on a path that no longer needs the receiver.
//--------------------------------------------------------------------------------------------
//@WRITTEN 0x005026a0 GuiHiddenButton::onAction
void SimGui::GuiHiddenButton::onAction()
{
   if (m_persistedFlag) {
      ActionCoordinator::setConsoleEnabled(true);
      return;
   }

   ActiveCtrl::onAction();
}

// GuiHiddenButton::write: three zero dwords, the flag, then ActiveCtrl's.
//@WRITTEN 0x005026b8 GuiHiddenButton::write
Persistent::Base::Error SimGui::GuiHiddenButton::write(StreamIO &sio, int version, int user)
{
   Int32 zero = 0;
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(m_persistedFlag);
   return ActiveCtrl::write(sio, version, user);
}

// GuiHiddenButton::read: three dwords into one discarded local, the flag, then ActiveCtrl's.
//@WRITTEN 0x00502738 GuiHiddenButton::read
Persistent::Base::Error SimGui::GuiHiddenButton::read(StreamIO &sio, int version, int user)
{
   Int32 discard;
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&m_persistedFlag);
   return ActiveCtrl::read(sio, version, user);
}

// GuiHiddenButton::inspectRead: ActiveCtrl's, then the flag under tag 0x62251.
//@WRITTEN 0x005027c8 GuiHiddenButton::inspectRead
void SimGui::GuiHiddenButton::inspectRead(Inspect *insp)
{
   ActiveCtrl::inspectRead(insp);
   insp->read(IDITG_WIN_TITLE_MARGIN, m_persistedFlag);
}

// GuiHiddenButton::inspectWrite: ActiveCtrl's, then the flag under tag 0x62251.
//@WRITTEN 0x005027f4 GuiHiddenButton::inspectWrite
void SimGui::GuiHiddenButton::inspectWrite(Inspect *insp)
{
   ActiveCtrl::inspectWrite(insp);
   insp->write(IDITG_WIN_TITLE_MARGIN, m_persistedFlag);
}
