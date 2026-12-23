#ifndef _SS_HUD_MTR_DAMAGE_H_
#define _SS_HUD_MTR_DAMAGE_H_

#include <ssHudControls.h>
#include <ts_RenderContext.h>

namespace TS { class PerspectiveCamera; }
class GFXSurface;

namespace SimGui {

// called by the original application's exit path.
void destroyHudPreviewLighting();

// The tagged factory is supplied by the shared persistent-tag translation unit.
class HudMtrDamage : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;
public:
   DECLARE_PERSISTENT(HudMtrDamage);
   class DisplayProfile {
   public:
      Point2I previewPosition;
      Point2I iconPosition;
      Int32 textVerticalOffset;
      DisplayProfile() {}
   };

   GFXBitmap *previewBitmap;
   GFXSurface *previewSurface;
   TS::PerspectiveCamera *previewCamera;
   float nearPlane;
   float farPlane;
   float fieldOfView;
   // neither constructor nor renderer
   // accesses these bytes; their role is not recovered.
   UInt8 unclassifiedPreviewState[12];
   TS::RenderContext renderContext;
   bool rotatePreview;
   float previewAngle;
   bool animatePreview;
   bool previewChanged;
   bool previewValid;
   bool previewPending;
   Int32 labelTag;
   const char *label;
   DisplayProfile profiles[ResourceSetCount];

   HudMtrDamage();
   void inspectRead(Inspect *inspector);
   void inspectWrite(Inspect *inspector);
   bool onAdd();
   void onRemove();
   void onPreRender();
   void onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect);
   void loadLayoutSettings();
   void saveLayoutSettings();
   void setHudDisplayMode(Int32 mode);
   Int32 getHudDisplayMode();
   void refreshHud();
   virtual void consumeTargetDirtyFlag();
   void renderShapePreview(SimObject *object, bool preview);
   void drawIconByDisplayMode(GFXSurface *surface, Point2I position);
   void drawCenteredIconWithMargin(GFXSurface *surface, Point2I position);
};

}
#endif
