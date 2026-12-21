#ifndef _SS_HUD_MTR_TARGET_H_
#define _SS_HUD_MTR_TARGET_H_

#include <hudMtrDamage.h>

namespace SimGui {

// RTTI, 0x318 bytes;.
class HudMtrTarget : public HudMtrDamage
{
   typedef HudMtrDamage Parent;
public:
   DECLARE_PERSISTENT(HudMtrTarget);

   const char *defaultLabel;
   bool trackTarget;
   SimObject *cachedTarget;

   HudMtrTarget();
   bool onAdd();
   void onPreRender();
   void onRender(GFXSurface *, Point2I, const Box2I &);
   void loadLayoutSettings();
   void saveLayoutSettings();
   void setHudDisplayMode(Int32 mode);
   Int32 getHudDisplayMode();
   void refreshHud();
   void consumeTargetDirtyFlag();
   float targetHeading(const TMat3F &transform);
};

}
#endif
