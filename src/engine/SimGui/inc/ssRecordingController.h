#ifndef _SSRECORDINGCONTROLLER_H_
#define _SSRECORDINGCONTROLLER_H_

#include "simGuiCtrl.h"
#include "simGuiTextEdit.h"
#include "simGuiSimpleText.h"

namespace SimGui
{

// tag SGrc, sizeof 0x1b8 over Control's 0x1ac: slots 5 (getClass),
// 7 (destructor: nothing of its own), 44 onWake and 53 onMessage (its
// Responder-side thunk is the compiler's).  The recording dialog's controller.
class RecordingController : public Control
{
   typedef Control Parent;
public:
   Control    *recordButton;   // tag 0x23387
   TextEdit   *fileNameEdit;   // tag 0x23386
   SimpleText *timeOutText;    // tag 0x23388

   DECLARE_PERSISTENT(RecordingController);
   RecordingController();
   ~RecordingController();
   void onWake();
   DWORD onMessage(SimObject *sender, DWORD msg);
};

}  // namespace SimGui

#endif
