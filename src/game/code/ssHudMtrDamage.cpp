#include <grdFile.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hudMtrDamage.h>
#include <g_surfac.h>
#include <gwDeviceManager.h>
#include <ssVehicleClass.h>
#include <ssHercQuery.h>
#include <simGame.h>

namespace SimGui {

#define HUD_DAMAGE_PREVIEW_SIZE 64
#define HUD_DAMAGE_PREVIEW_NEAR 1.0f
#define HUD_DAMAGE_PREVIEW_FAR 1.0e7f
#define HUD_DAMAGE_PREVIEW_FOV 0.3f
#define HUD_DAMAGE_PREVIEW_TILT (-0.39f)
#define HUD_DAMAGE_PREVIEW_ROTATION_STEP 0.1f
#define HUD_DAMAGE_PREVIEW_RADIUS_MARGIN 1.3f
#define HUD_DAMAGE_LIGHT_ROTATION 0.7f

static TS::SceneLighting *damagePreviewLighting = 0;
static TS::Light *damagePreviewLight = 0;
static TS::PointArray damagePreviewPoints;

//@WRITTEN 0x00523200 SimGui::HudMtrDamage::HudMtrDamage
HudMtrDamage::HudMtrDamage()
{
   previewBitmap = 0;
   previewValid = false;
   previewSurface = 0;
   previewCamera = 0;
   rotatePreview = true;
   animatePreview = true;
   previewChanged = true;
   previewAngle = 0;
   labelTag = IDSTR_STATUS;
   label = 0;
   previewPending = false;

   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[0].firstBitmapTag = IDBMP_DAMAGE_SELF_LOW;
   m_resourceSets[0].extent.set(100, 100);
   profiles[0].previewPosition.set(5, 0);
   profiles[0].iconPosition.set(2, 15);
   profiles[0].textVerticalOffset = 6;
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_resourceSets[1].firstBitmapTag = IDBMP_DAMAGE_SELF;
   m_resourceSets[1].extent.set(100, 100);
   profiles[1].previewPosition.set(10, 1);
   profiles[1].iconPosition.set(2, 30);
   profiles[1].textVerticalOffset = 25;
   m_options.push_back(OptionRotate);
   m_options.push_back(OptionAnimate);
   m_options.push_back(OptionRotateAndAnimate);
}

//@WRITTEN 0x005233bc SimGui::HudMtrDamage::onAdd
bool HudMtrDamage::onAdd()
{
   if (!Parent::onAdd())
      return false;
   previewBitmap = GFXBitmap::create(HUD_DAMAGE_PREVIEW_SIZE, HUD_DAMAGE_PREVIEW_SIZE, 8);
   previewBitmap->attribute |= BMA_TRANSPARENT;
   previewSurface = deviceManager.getGFXDeviceManager()->createMemSurface(previewBitmap);
   fieldOfView = HUD_DAMAGE_PREVIEW_FOV;
   nearPlane = HUD_DAMAGE_PREVIEW_NEAR;
   farPlane = HUD_DAMAGE_PREVIEW_FAR;
   previewCamera = new TS::PerspectiveCamera(RectI(Point2I(0, 0), Point2I(639, 479)),
                                             RectF(Point2F(-320.0f, 240.0f), Point2F(320.0f, -240.0f)),
                                             256.0f, 1.0e8f);
   m_resourceSets[0].extent.set(m_resourceSets[0].firstBitmap->getWidth() + 2,
                                 m_resourceSets[0].font->getHeight() +
                                 (m_resourceSets[0].firstBitmap->getHeight() +
                                  profiles[0].iconPosition.y) + 2);
   m_resourceSets[1].extent.set(m_resourceSets[1].firstBitmap->getWidth() + 2,
                                 m_resourceSets[1].font->getHeight() +
                                 (m_resourceSets[1].firstBitmap->getHeight() +
                                  profiles[1].iconPosition.y) + 2);
   label = SimTagDictionary::getString(manager, labelTag);
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
   return true;
}

//@WRITTEN 0x00523a38 SimGui::HudMtrDamage::onRemove
void HudMtrDamage::onRemove()
{
   deviceManager.getGFXDeviceManager()->freeMemSurface(previewSurface);
   delete previewBitmap;
   previewBitmap = 0;
   delete previewCamera;
   previewCamera = 0;
   Parent::onRemove();
}

//@WRITTEN 0x00523b24 SimGui::destroyHudPreviewLighting
void destroyHudPreviewLighting()
{
   if (damagePreviewLighting) {
      delete damagePreviewLighting;
      delete damagePreviewLight;
      damagePreviewLighting = 0;
      damagePreviewLight = 0;
   }
}

//@WRITTEN 0x00523b54 SimGui::HudMtrDamage::renderShapePreview
void HudMtrDamage::renderShapePreview(SimObject *object, bool preview)
{
   Resource<GFXPalette> &palette = SimGame::get()->getWorld(SimGame::CLIENT)->getPalette();
   previewSurface->setPalette(palette, 0, 256, true);
   previewValid = false;

   SSTargetQueryReply query;
   query.type = SS_QUERY_TARGET;
   query.teamMask = 0;
   query.definitionBase = 0;
   query.displayText = 0;
   if (object && object->processQuery(&query)) {
      ESShapeInstance *shape = static_cast<ESShapeInstance *>(query.shapeInstance);
      if (shape) {
         shape->pushDetailLevelRecursive();
         if (animatePreview) {
            shape->commitDetailLevelAndUpdate();
         } else {
            TS::ShapeInstance::Thread *thread = query.animationThread;
            if (thread) {
               int state, sequence, transition, forwardTransition, backwardTransition;
               float timeScale, position;
               thread->getStatus(state, timeScale, position, sequence,
                                 transition, forwardTransition, backwardTransition);
               thread->SetSequence(0, 0.0f, true);
               thread->SetPosition(0.0f);
               shape->commitDetailLevelAndUpdate();
               thread->setStatus(state, timeScale, position, sequence,
                                 transition, forwardTransition, backwardTransition);
            }
         }

         float halfWindow = tan(fieldOfView) * nearPlane;
         previewCamera->setWorldViewport(RectF(-halfWindow, halfWindow, halfWindow, -halfWindow));
         previewCamera->setNearDist(nearPlane);
         previewCamera->setFarDist(farPlane);
         TMat3F transform;
         transform.identity();
         transform.p = shape->getShape().fCenter;
         previewCamera->lock();
         transform.p.y -= previewCamera->projectionDistance(float(HUD_DAMAGE_PREVIEW_SIZE), shape->getShape().fRadius) +
                          shape->getShape().fRadius * HUD_DAMAGE_PREVIEW_RADIUS_MARGIN;
         previewCamera->unlock();
         if (rotatePreview) {
            previewAngle += HUD_DAMAGE_PREVIEW_ROTATION_STEP;
            if (previewAngle > M_2PI)
               previewAngle -= float(M_2PI);
         }
         transform.postRotateX(HUD_DAMAGE_PREVIEW_TILT);
         transform.postRotateZ(previewAngle);
         transform.flags |= TMat3F::Matrix_HasTranslation;
         Point3F lightPosition;
         lightPosition = transform.p;
         transform.inverse();
         previewCamera->setTWC(transform);
         previewCamera->setScreenViewport(RectI(0, 0, HUD_DAMAGE_PREVIEW_SIZE, HUD_DAMAGE_PREVIEW_SIZE));

         if (!damagePreviewLighting) {
            damagePreviewLighting = new TS::SceneLighting;
            damagePreviewLighting->setAmbientIntensity(ColorF(0.7f, 0.7f, 0.7f));
            damagePreviewLight = new TS::Light;
            damagePreviewLight->setType(TS::Light::LightDirectional);
            damagePreviewLight->setIntensity(1.0f, 1.0f, 1.0f);
            damagePreviewLighting->installLight(damagePreviewLight);
         }
         damagePreviewLight->setPosition(lightPosition);
         damagePreviewLight->setAim(Point3F((float)-sin(double(previewAngle) + double(HUD_DAMAGE_LIGHT_ROTATION)),
                                            (float)cos(double(previewAngle) + double(HUD_DAMAGE_LIGHT_ROTATION)), 0.0f));
         renderContext.setCamera(previewCamera);
         damagePreviewPoints.reset();
         renderContext.setPointArray(&damagePreviewPoints);
         renderContext.setSurface(previewSurface);
         renderContext.setLights(damagePreviewLighting);
         renderContext.lock(false);
         previewSurface->draw3DBegin();
         Point3F quad[4];
         quad[0].set(0.0f, 0.0f, 0.0f);
         quad[1].set(float(HUD_DAMAGE_PREVIEW_SIZE), 0.0f, 0.0f);
         quad[2].set(float(HUD_DAMAGE_PREVIEW_SIZE), float(HUD_DAMAGE_PREVIEW_SIZE), 0.0f);
         quad[3].set(0.0f, float(HUD_DAMAGE_PREVIEW_SIZE), 0.0f);
         previewSurface->setFillMode(GFX_FILL_CONSTANT);
         previewSurface->setHazeSource(GFX_HAZE_NONE);
         previewSurface->setShadeSource(GFX_SHADE_NONE);
         previewSurface->setAlphaSource(GFX_ALPHA_NONE);
         previewSurface->setFillColor(0, 0xffffffff);
         previewSurface->setZTest(GFX_ZWRITE);
         previewSurface->addVertex(&quad[0], (DWORD)0);
         previewSurface->addVertex(&quad[1], (DWORD)0);
         previewSurface->addVertex(&quad[2], (DWORD)0);
         previewSurface->addVertex(&quad[3], (DWORD)0);
         previewSurface->emitPoly();
         previewSurface->setZTest(GFX_ZTEST_AND_WRITE);
         shape->resetDamageMaterialsRecursive(preview);
         shape->render(renderContext);
         shape->selectSkinMaterialsRecursive();
         previewSurface->draw3DEnd();
         renderContext.unlock();
         shape->popDetailLevelRecursive();
         previewValid = true;
         previewChanged = false;
      }
   }
}

//@WRITTEN 0x00524edc SimGui::HudMtrDamage::refreshHud
void HudMtrDamage::refreshHud()
{
   previewPending = true;
}

//@WRITTEN 0x00524ee4 SimGui::HudMtrDamage::onPreRender
void HudMtrDamage::onPreRender()
{
   if (previewPending) {
      renderShapePreview(m_watchedVehicle, true);
      previewPending = false;
   }
}

//@WRITTEN 0x00524f08 SimGui::HudMtrDamage::consumeTargetDirtyFlag
void HudMtrDamage::consumeTargetDirtyFlag()
{
   Vehicle *vehicle = m_watchedVehicle;
   UInt8 changed = vehicle->latchedFlagByte;
   vehicle->latchedFlagByte = 0;
   if (changed)
      previewChanged = true;
}

//@WRITTEN 0x00524f28 SimGui::HudMtrDamage::onRender
void HudMtrDamage::onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect)
{
   Point2I p(profiles[m_canvasMeetsMinimumResolution].iconPosition.x + offset.x,
             profiles[m_canvasMeetsMinimumResolution].iconPosition.y + offset.y);
   if (phaseTick()) {
      if (m_phaseMode == 1) drawIconByDisplayMode(surface, p);
      else drawCenteredIconWithMargin(surface, p);
   } else {
   Parent::onRender(surface, offset, updateRect);
   if (m_isShown && m_watchedVehicle) {
      consumeTargetDirtyFlag();
      if (blinkTick() && (animatePreview || rotatePreview || previewChanged)) {
         previewPending = true;
         onPreRender();
         surface->setTextureMap(previewBitmap);
         surface->flushTexture(previewBitmap, true);
         surface->setTextureMap(previewBitmap);
      }
      surface->setFillMode(GFX_FILL_CONSTANT);
      surface->setHazeSource(GFX_HAZE_NONE);
      surface->setShadeSource(GFX_SHADE_NONE);
      surface->setAlphaSource(GFX_ALPHA_CONSTANT);
      surface->setConstantAlpha(SS_HUD_OVERLAY_OPACITY);
      surface->drawBitmap2d(m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap, &p);
      surface->setAlphaSource(GFX_ALPHA_NONE);
      if (label) {
         Point2I size = root->getContentControl()->getExtent();
         RectI clip(0, 0, size.x - 1, size.y - 1);
         *surface->getClipRect() = clip;
         p.set(offset.x + (extent.x >> 1),
               offset.y + extent.y - m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() - 2);
         Int32 width = m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth(label);
         p.x -= width >> 1;
         if (p.x < 0) p.x = 0;
         if (p.x + width > size.x) p.x = size.x - width;
         surface->drawText_p(m_resourceSets[m_canvasMeetsMinimumResolution].font, &p, label);
      }
      if (previewValid) {
         p.set(profiles[m_canvasMeetsMinimumResolution].previewPosition.x + offset.x,
               profiles[m_canvasMeetsMinimumResolution].previewPosition.y + offset.y);
         if (m_canvasMeetsMinimumResolution == SS_HUD_HIGH_RESOLUTION)
            surface->drawBitmap2d(previewBitmap, &p);
         else {
            Point2I size;
            surface->drawBitmap2d(previewBitmap, &p, &size.set(HUD_DAMAGE_PREVIEW_SIZE / 2, HUD_DAMAGE_PREVIEW_SIZE / 2));
         }
      }
   }
   }
}

//@WRITTEN 0x0052526c SimGui::HudMtrDamage::drawIconByDisplayMode
void HudMtrDamage::drawIconByDisplayMode(GFXSurface *surface, Point2I position)
{
   switch(m_phaseIndex) {
   case PhaseStage1A:
   case PhaseStage1B: {
      Point2I p(position.x + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() >> 1),
                 position.y + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1));
      surface->drawPoint2d(&p, SS_HUD_CLOSE_BOX_COLOR_IDLE);
      break;
   }
   case PhaseStage2A:
   case PhaseStage2B: {
      Point2I p(position.x + 20,
                 position.y + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1));
      Point2I q(position.x + m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20, p.y);
      surface->drawLine2d(&p, &q, SS_HUD_CLOSE_BOX_COLOR_IDLE);
      break;
   }
   case PhaseStage3A:
   case PhaseStage3B: {
      Point2I p(position.x + 10, position.y + 20);
      Point2I size(m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20,
                    m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() - 40);
      surface->drawBitmap2d(m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap, &p, &size);
   }
   case PhaseEnd:
      if(m_phaseIndex == PhaseStage3B) m_phaseMode = 0;
   }
}

//@WRITTEN 0x005253d0 SimGui::HudMtrDamage::drawCenteredIconWithMargin
void HudMtrDamage::drawCenteredIconWithMargin(GFXSurface *surface, Point2I position)
{
   switch(m_phaseIndex) {
   case PhaseStage1A:
   case PhaseStage1B: {
      Point2I p(position.x + 10, position.y + 20);
      Point2I size(m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20,
                    m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() - 40);
      surface->drawBitmap2d(m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap, &p, &size);
      break;
   }
   case PhaseStage2A:
   case PhaseStage2B: {
      Point2I p(position.x + 20,
                 position.y + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1));
      Point2I q(position.x + m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20, p.y);
      surface->drawLine2d(&p, &q, SS_HUD_CLOSE_BOX_COLOR_IDLE);
      break;
   }
   case PhaseStage3A:
   case PhaseStage3B: {
      Point2I p(position.x + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() >> 1),
                 position.y + (m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1));
      surface->drawPoint2d(&p, SS_HUD_CLOSE_BOX_COLOR_IDLE);
      break;
   }
   case PhaseEnd:
      m_phaseMode = 0;
      setVisible(false);
   }
}

//@WRITTEN 0x00525538 SimGui::HudMtrDamage::loadLayoutSettings
void HudMtrDamage::loadLayoutSettings()
{
   Parent::loadLayoutSettings();
   if (m_layoutSettings[0] & 1) rotatePreview = true;
   else rotatePreview = false;
   previewAngle = m_layoutSettings.real(3);
   if (m_layoutSettings[0] & 2) animatePreview = true;
   else animatePreview = false;
}

//@WRITTEN 0x00525584 SimGui::HudMtrDamage::saveLayoutSettings
void HudMtrDamage::saveLayoutSettings()
{
   memset(&m_layoutSettings, 0, sizeof(m_layoutSettings));
   if (rotatePreview)
      m_layoutSettings[0] |= 1;
   m_layoutSettings.real(3) = previewAngle;
   if (animatePreview)
      m_layoutSettings[0] |= 2;
   Parent::saveLayoutSettings();
}

//@WRITTEN 0x005255d4 SimGui::HudMtrDamage::setHudDisplayMode
void HudMtrDamage::setHudDisplayMode(Int32 mode)
{
   switch (mode) {
   case OptionRotate:
      rotatePreview = true;
      animatePreview = false;
      break;
   case OptionAnimate:
      rotatePreview = false;
      animatePreview = true;
      break;
   case OptionRotateAndAnimate:
      rotatePreview = true;
      animatePreview = true;
      break;
   default:
      rotatePreview = false;
      animatePreview = false;
      Parent::setHudDisplayMode(mode);
   }
   saveLayoutSettings();
}

//@WRITTEN 0x00525638 SimGui::HudMtrDamage::getHudDisplayMode
Int32 HudMtrDamage::getHudDisplayMode()
{
   if (isHudShown()) {
      if (rotatePreview && animatePreview) return OptionRotateAndAnimate;
      if (rotatePreview) return OptionRotate;
      if (animatePreview) return OptionAnimate;
      return OptionOn;
   }
   return OptionOff;
}

//@WRITTEN 0x0052568c SimGui::HudMtrDamage::inspectRead
void HudMtrDamage::inspectRead(Inspect *inspector)
{
   Parent::inspectRead(inspector);
}

//@WRITTEN 0x00525694 SimGui::HudMtrDamage::inspectWrite
void HudMtrDamage::inspectWrite(Inspect *inspector)
{
   Parent::inspectWrite(inspector);
}

}
