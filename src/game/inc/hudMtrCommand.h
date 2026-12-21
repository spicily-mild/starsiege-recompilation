#ifndef _SS_HUD_MTR_COMMAND_H_
#define _SS_HUD_MTR_COMMAND_H_

#include <ssHudControls.h>
#include <simAction.h>

struct SSOrderEntry;

namespace SimGui {

class HudMtrCommand : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;
public:
   DECLARE_PERSISTENT(HudMtrCommand);

   class DisplayProfile {
   public:
      Point2I padding;          // horizontal padding and row spacing
      Int32 maximumWidth;
      Int32 minimumWidth;
      Int32 unclassified;       // ctor writes 2/3; no read in the recovered meter methods
      Int32 iconYOffset;
      DisplayProfile() {}
   };

   DisplayProfile profiles[ResourceSetCount];
   Int32 unclassifiedState;                 // ctor and recovered meter methods do not access it
   SimActionMap actionMap;
   Int32 previousActiveSquadCount;

   HudMtrCommand();
   bool processEvent(const SimEvent *event);
   bool onAdd();
   void onRemove();
   void onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect);
   void onPreRender();
   void setCanvasMeetsMinimumResolution(Int32 resolution);
   void setHudDisplayMode(Int32 mode);
   Int32 getHudDisplayMode();
   void refreshHud();

   void buildDefaultActionMap();
   void popCommandActionMap();
   bool handleCommandMenuTarget(const SimActionEvent *event);
   Int32 selectGlobalNameList(unsigned char general);
   void setOrderTarget(const SSOrderEntry &entry);
};

}
#endif
