#ifndef _SSGUISLIDER_H_
#define _SSGUISLIDER_H_

//
// SimGui::GuiSlider ('SHsl', original, factory, implicit): the
// horizontal slider of the Options screen.  It is an ActiveCtrl that draws a 13-frame bitmap array (end caps, a stretched track, the thumb), keeps its
// position as a fraction of the track in [0, 1] and maps the fraction to a value in [min, max] with the default pinned to the middle of the track (the
// lower half runs min..default, the upper half default..max).  The value lives in the console variable the .gui names; four of those variables also have
// a side effect on the game (gamma, the CD volume, the 2D and 3D sound volumes), which kind selects.  The members are defined at the end of
// simGuiPersTags.cpp.
//
#include <simResource.h>
#include <g_barray.h>
#include <inspect.h>
#include "simGuiActiveCtrl.h"

namespace SimGui
{

   // What a slider does besides storing its value; bindSliderToPreference picks it from the console variable's name.
   enum
   {
      SLIDER_KIND_PLAIN = 0,              // any other variable: the value is only stored
      SLIDER_KIND_GAMMA,                  // $pref::Display::gammaValue: setGamma(simCanvas, ...) and a texture cache flush on OpenGL
      SLIDER_KIND_CD_AUDIO_VOLUME,        // $pref::CDAudioVolume: the redbook device's volume
      SLIDER_KIND_SOUND_MUSIC_VOLUME,        // $pref::2DAudioVolume: the shell music volume
      SLIDER_KIND_SOUND_POSITIONAL_VOLUME
   };

   class GuiSlider : public ActiveCtrl
   {
   public:
      Resource<GFXBitmapArray> m_frames;      // the 13 slider frames (tag 0x2981f), every one transparent
      float                    m_min;         // the value at fraction 0   (ctor 0)
      float                    m_default;     // the value at fraction 0.5 (ctor 0.5)
      float                    m_max;         // the value at fraction 1   (ctor 1)
      Int32                    m_unused;         // not touched by any slider member
      bool                     m_dragging;    // the thumb is held (ctor 0); set by onMouseDown, cleared by onMouseUp
      bool                     m_pageLeft;    // the press was left of the thumb (ctor 1); a held press pages toward the pointer
      Int32                    m_kind;        // SliderKind (ctor 0)
      float                    m_fraction;    // the thumb position along the track, 0..1 (ctor 0)
      float                    m_keyStep;     // the fraction one arrow key moves (ctor 0.05)
      float                    m_pageStep;    // the fraction one held press outside the thumb moves (ctor 0.1)
      Int32                    m_tickColor;   // the palette index of the three tick marks (ctor 0xee)

      DECLARE_PERSISTENT(GuiSlider);
      GuiSlider();

      Persistent::Base::Error write(StreamIO &sio, int version, int user);
      Persistent::Base::Error read(StreamIO &sio, int version, int user);
      void inspectRead(Inspect *insp);
      void inspectWrite(Inspect *insp);
      bool onAdd();
      void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
      void onWake();
      void onMouseDown(const Event &event);
      void onMouseUp(const Event &event);
      void onMouseDragged(const Event &event);
      void onKeyDown(const Event &event);
      void onKeyRepeat(const Event &event);
      void onMouseEnter(const Event &event);
      void onMouseRepeat(const Event &event);

      void applyPreferenceEffect();
      void reloadFramesFromTag(Int32 tag);
      void setValue(float value);
      void setFloatVariable(float value);                                    // Control's with this slider's calling shape
      float getValue();
      bool adjustByKey(const Event &event);
      void updateFromMouse(const Event &event);
      Int32 getThumbOffset();
      void setFractionFromDrag(Int32 x);
      bool hitTestThumb(Point2I pt);
      void bindSliderToPreference(float min, float def, float max, const char *name);   // the name is last: HudDlgPrefPopUp::onAdd reads the range first
      void syncControlToConsoleVariable();

      // The thumb's place, limited to the track; every writer of m_fraction goes through it.
      void setFraction(float f)
      {
         if (f < 0.0f)
            f = 0.0f;
         if (f > 1.0f)
            f = 1.0f;
         m_fraction = f;
      }
   };

}  // namespace SimGui

#endif
