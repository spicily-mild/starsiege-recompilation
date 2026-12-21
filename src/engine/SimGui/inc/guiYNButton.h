#ifndef _SSGUIYNBUTTON_H_
#define _SSGUIYNBUTTON_H_

//
// SimGui::GuiYNButton ('ESyn', sizeof 0x2f4, implicit ctor and dtor, getClass)
// The YES / NO radio pair of the Options screen.  One control, two halves: the left half (YES) and the
// right half (NO), each with its own
// bevelled frame bitmap out of a seven-frame array (tag 0x29819), the half that matches the state drawn in the highlight font and with the bright
// fill.  A click (or RETURN) sets the state, and onAction posts the message the .gui names for that state: the first persisted dword for YES, the
// second for NO.  The state byte is written by OptionsDelegate::loadGameplayOptionCheckboxes.
//
#include <simResource.h>
#include <g_barray.h>
#include <inspect.h>
#include "simGuiSimpleText.h"

namespace SimGui
{

   class GuiYNButton : public SimpleText
   {
   public:
      Int32                    m_yesMessage;  // posted by onAction while the state is YES (ctor 0); persisted first
      Int32                    m_noMessage;   // posted while the state is NO (ctor 0); persisted second
      Int32                    m_unused;         // not touched by any member
      Resource<GFXBitmapArray> m_frames;      // the seven frames (tag 0x29819), every one transparent
      bool                     m_state;       // true = YES (ctor 1)

      DECLARE_PERSISTENT(GuiYNButton);
      GuiYNButton();

      Persistent::Base::Error write(StreamIO &sio, int version, int user);
      Persistent::Base::Error read(StreamIO &sio, int version, int user);
      void inspectRead(Inspect *insp);
      void inspectWrite(Inspect *insp);
      bool onAdd();
      void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
      void onAction();
      void onMouseDown(const Event &event);
      void onKeyDown(const Event &event);
      void onMouseEnter(const Event &event);

      void loadFrames(Int32 tag);
      void drawYesHalf(GFXSurface *sfc, Point2I offset);
      void drawNoHalf(GFXSurface *sfc, Point2I offset);
   };

   // The original size.

}  // namespace SimGui

#endif
