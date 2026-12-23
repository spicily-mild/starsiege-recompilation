#include <ssSubsystemQueries.h>
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hudMtrTarget.h>
#include <ssVehicleClass.h>
#include <ssHercQuery.h>
#include <ssHercEvents.h>
#include <math.h>
#include <string.h>
#include <ssTags.h>

namespace SimGui {

enum {
   TargetLabelTag = IDSTR_TARGET,
   TargetLowBitmap = IDBMP_DAMAGE_TAR_LOW,
   TargetHighBitmap = IDBMP_DAMAGE_TAR,
   RotateLayoutBit = 1,
   AnimateLayoutBit = 2,
   TrackLayoutBit = 4
};

//@WRITTEN 0x005257f8 SimGui::HudMtrTarget::HudMtrTarget
HudMtrTarget::HudMtrTarget()
{
   labelTag = TargetLabelTag;
   trackTarget = false;
   cachedTarget = 0;
   m_resourceSets[0].firstBitmapTag = TargetLowBitmap;
   profiles[0].iconPosition.set(-1, 15);
   m_resourceSets[1].firstBitmapTag = TargetHighBitmap;
   profiles[1].iconPosition.set(-2, 30);
   m_options.push_back(OptionTrack);
   m_options.push_back(OptionTrackAndAnimate);
}

//@WRITTEN 0x005258bc SimGui::HudMtrTarget::onAdd
bool HudMtrTarget::onAdd()
{
   if (!Parent::onAdd()) return false;
   defaultLabel = label;
   return true;
}

//@WRITTEN 0x005258e0 SimGui::HudMtrTarget::refreshHud
void HudMtrTarget::refreshHud()
{
   previewPending = true;
}

//@WRITTEN 0x005258e8 SimGui::HudMtrTarget::onPreRender
void HudMtrTarget::onPreRender()
{
   if (previewPending) {
      if (m_watchedVehicle)
         renderShapePreview(m_watchedVehicle->trackedTarget, false);
      previewPending = false;
   }
}

//@WRITTEN 0x00525918 SimGui::HudMtrTarget::consumeTargetDirtyFlag
void HudMtrTarget::consumeTargetDirtyFlag()
{
   SimObject *target = m_watchedVehicle->trackedTarget;
   if (!target) {
      previewValid = false;
   } else {
      SimQuery query;
      query.type = SS_Q_TAKE_LATCHED_FLAG;
      if (target->processQuery(&query) || target != cachedTarget)
         previewChanged = true;
   }
   cachedTarget = target;
   if (!(label = m_watchedVehicle->targetDisplayName)) label = defaultLabel;
}

//@WRITTEN 0x00525988 SimGui::HudMtrTarget::loadLayoutSettings
void HudMtrTarget::loadLayoutSettings()
{
   Parent::loadLayoutSettings();
   rotatePreview = (m_layoutSettings[0] & RotateLayoutBit) != 0;
   previewAngle = m_layoutSettings.real(3);
   animatePreview = (m_layoutSettings[0] & AnimateLayoutBit) != 0;
   trackTarget = (m_layoutSettings[0] & TrackLayoutBit) != 0;
   if (trackTarget) rotatePreview = false;
}

//@WRITTEN 0x005259e4 SimGui::HudMtrTarget::saveLayoutSettings
void HudMtrTarget::saveLayoutSettings()
{
   memset(&m_layoutSettings, 0, sizeof(m_layoutSettings));
   if (rotatePreview) m_layoutSettings[0] |= RotateLayoutBit;
   m_layoutSettings.real(3) = previewAngle;
   if (animatePreview) m_layoutSettings[0] |= AnimateLayoutBit;
   if (trackTarget) m_layoutSettings[0] |= TrackLayoutBit;
   HudMtrCtrl::saveLayoutSettings();
}

//@WRITTEN 0x00525a44 SimGui::HudMtrTarget::setHudDisplayMode
void HudMtrTarget::setHudDisplayMode(Int32 mode)
{
   trackTarget = false;
   switch (mode) {
      case OptionTrack:
         trackTarget = true; rotatePreview = false; animatePreview = false;
         break;
      case OptionTrackAndAnimate:
         trackTarget = true; rotatePreview = false; animatePreview = true;
         break;
      default:
         Parent::setHudDisplayMode(mode);
   }
   saveLayoutSettings();
}

//@WRITTEN 0x00525a9c SimGui::HudMtrTarget::getHudDisplayMode
Int32 HudMtrTarget::getHudDisplayMode()
{
   if (isHudShown()) {
      if (trackTarget && animatePreview) return OptionTrackAndAnimate;
      if (trackTarget) return OptionTrack;
      if (rotatePreview && animatePreview) return OptionRotateAndAnimate;
      if (rotatePreview) return OptionRotate;
      if (animatePreview) return OptionAnimate;
      return OptionOn;
   }
   return OptionOff;
}

//@WRITTEN 0x00525b18 SimGui::HudMtrTarget::onRender
void HudMtrTarget::onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect)
{
   if (trackTarget) {
      SimObject *target = m_watchedVehicle->trackedTarget;
      float angle = 0.0f;
      SSMountNodeQuery query;
      query.type = SS_QUERY_MOUNT_NODE;
      m_watchedVehicle->processQuery((SimQuery *)&query);
      Point3F difference = query.tmat.p;
      if (target && target->processQuery((SimQuery *)&query)) {
         angle = targetHeading(query.tmat);
         difference -= query.tmat.p;
         if (difference.x != 0.0f || difference.y != 0.0f) {
            float dx = difference.x;
            float dy = difference.y;
            angle = (float)(atan2((double)dy, (double)dx) + (SS_DEGREES( 90.0 ) - angle));
         }
      }
      if (angle != previewAngle) {
         previewAngle = angle;
         previewChanged = true;
      }
   }
   Parent::onRender(surface, offset, updateRect);
}

//@WRITTEN 0x00525c44 SimGui::HudMtrTarget::targetHeading
float HudMtrTarget::targetHeading(const TMat3F &transform)
{
   Point3F row;
   transform.getRow(0, &row);
   if (row.x != 0.0f || row.y != 0.0f) {
      Point2F planar = row;
      return (float)atan2((double)planar.y, (double)planar.x);
   }
   return 0.0f;
}

}
