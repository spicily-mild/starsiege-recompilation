#ifndef _SSHUDMTRWEAPDISPLAY_H_
#define _SSHUDMTRWEAPDISPLAY_H_

#include <ssHudControls.h>

namespace SimGui {

// RTTI: 0x2fc bytes, derived from HudMtrCtrl.  The two
// 0x2c-byte records are constructed and destroyed.
class HudMtrWeapDisplay : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;
public:
   DECLARE_PERSISTENT( HudMtrWeapDisplay );
   struct DispConsts {
      Resource<GFXFont> grayFont;
      Resource<GFXFont> dimFont;
      Int32 columnGap, rowGap, baseline, groupWidth, nameWidth;
      Int32 gaugeWidth, rowHeight, headerGap, slack;
   };
   DispConsts m_display[2];
   Int32 m_extraCount;
   Int32 m_firstExtra;
   Int32 m_weaponHeight;

   HudMtrWeapDisplay();
   bool onAdd();
   void onPreRender();
   void onRender( GFXSurface *, Point2I, const Box2I & );
   void setHudDisplayMode( Int32 );
   Int32 getHudDisplayMode();
};

}
#endif
