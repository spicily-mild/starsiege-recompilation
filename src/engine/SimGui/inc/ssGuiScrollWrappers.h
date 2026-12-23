#ifndef _SSGUISCROLLWRAPPERS_H_
#define _SSGUISCROLLWRAPPERS_H_

#include "ssShellControls.h"

namespace SimGui
{

   //-------------------------------------------------------------------------
   // The three Options/Join-screen scroll wrappers that are not in ssServerPhoneLists.h.  Each is a GuiFancyScrollList (RTTI base list: one base,
   // GuiFancyScrollList at +0, flags 3) of the same sizeof 0x1dc, so none adds a field.  Each overrides slots 5 (getClass), 7 (destructor) and 44
   // (onWake, which makes its list and hands it to replaceChildObject) and inherits layoutChildren (53), onPreRender (43) and the rest.
   //   GuiActionScrollList / Responder  factory  tag 'Gsas'  onWake
   //   GuiIRCServerScrollList / Responder  factory  tag 'Sssl'  onWake
   //   GuiIRCChannelScrollList / Responder                      tag 'Sisl'  onWake
   // The factories call the GuiFancyScrollList constructor and store the two vtables themselves, so the classes have no constructor of
   // their own.  GuiActionScrollList's destructor leaves the vtables alone (the implicit one); the two IRC ones store them back first.
   //-------------------------------------------------------------------------
   class GuiActionScrollList : public GuiFancyScrollList
   {
   public:
      DECLARE_PERSISTENT( GuiActionScrollList );     // tag 'Gsas'; getClass
      void onWake();
   };

   class GuiIRCServerScrollList : public GuiFancyScrollList
   {
   public:
      DECLARE_PERSISTENT( GuiIRCServerScrollList );  // tag 'Sssl'; getClass
      ~GuiIRCServerScrollList() {}
      void onWake();
   };

   class GuiIRCChannelScrollList : public GuiFancyScrollList
   {
   public:
      DECLARE_PERSISTENT( GuiIRCChannelScrollList ); // tag 'Sisl'; getClass
      ~GuiIRCChannelScrollList() {}
      void onWake();
   };

}  // namespace SimGui

#endif
