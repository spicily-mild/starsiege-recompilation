#include "ssTags.h"
#include "console.h"

#include "ssRecordingController.h"

bool validateShellFileName( const char *name, SimGui::Canvas *canvas );

namespace SimGui
{
// RecordingController::RecordingController: Control's, then the button and edit
// pointers cleared (not the text).
//@WRITTEN 0x0054efac RecordingController::RecordingController
RecordingController::RecordingController()
{
   recordButton = NULL;
   fileNameEdit = NULL;
}

// RecordingController::~RecordingController: nothing of its own; Control's.
//@WRITTEN 0x0054efd8 RecordingController::~RecordingController
RecordingController::~RecordingController()
{
}

// RecordingController::onWake: the three children, then the time-out line:
// string 0x1fe83 formatted with $Pref::RecordTimeOut when it is set, else string 0x1fe84.
// Control's onWake is not called.
//@WRITTEN 0x0054f00c RecordingController::onWake
void RecordingController::onWake()
{
   char buf[256];
   fileNameEdit = (TextEdit *)findControlWithTag(IDRCC_EDT_FILENAME);
   recordButton = findControlWithTag(IDRCC_BTN_OK);
   timeOutText  = (SimpleText *)findControlWithTag(IDRCC_TXT_TIMEOUT);
   int timeOut = Console->getIntVariable("$Pref::RecordTimeOut");
   if (timeOut)
   {
      sprintf(buf, SimTagDictionary::getString(IDSTR_BATTLE_RECORD_TIME_LIMIT), timeOut);
      timeOutText->setText(buf);
   }
   else
      timeOutText->setText(SimTagDictionary::getString(IDSTR_BATTLE_RECORD_ENTIRETY));
}

// RecordingController::onMessage.  0x23387 (record): the file name less a
// trailing ".rec", and when validateShellFileName passes it, record("<name>") and 0x1adb1 from this
// control to the canvas; 0 either way.  Anything else is Responder's.
//@WRITTEN 0x0054f0b4 RecordingController::onMessage
DWORD RecordingController::onMessage(SimObject *sender, DWORD msg)
{
   switch (msg)
   {
      case IDRCC_BTN_OK:
      {
         char fileName[92];                                             // the frame is 0x5c bytes
         fileNameEdit->getText(fileName);
         int len = strlen(fileName);
         if (len >= 4 && !stricmp(fileName + len - 4, ".rec"))
            fileName[len - 4] = '\0';
         if (validateShellFileName(fileName, root))
         {
            Console->evaluatef("record(\"%s\");", fileName);
            root->onMessage(this, IDDLG_OK);
         }
         break;
      }
      default:
         return Parent::onMessage(sender, msg);
   }
   return 0;
}
}
