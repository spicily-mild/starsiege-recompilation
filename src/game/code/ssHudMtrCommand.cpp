#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hudMtrCommand.h>
#include <ssOrderList.h>
#include <ssCampaignSquadState.h>
#include <g_surfac.h>
#include <ssVehicleClass.h>
#include <esNavMarker.h>

SSOrderList gGeneralOrders;
SSOrderList gSquadOrders;

int  gSSOrderMenuIndex = 0;
bool gSSOrderMenuDirty = false;
// The five order-menu bytes handleInGameCommand sets; inc/triggerCommand.h says what each is.
unsigned char gSSOrderMenuGeneral = 1;
unsigned char gSSOrderMenuActive  = 0;
unsigned char gSSOrderMenuSquad[ 3 ] = { 0, 0, 0 };

namespace SimGui {

#define HUD_COMMAND_ITEMS_PER_PAGE 9
#define HUD_COMMAND_CANCEL_INDEX 10
#define HUD_COMMAND_BORDER_COLOR 0xf6
#define HUD_COMMAND_BACKGROUND_COLOR 0xf7
#define HUD_COMMAND_TARGET_MASK 0x12002
#define HUD_COMMAND_RAY_LENGTH 2000.0f
#define HUD_COMMAND_DEFAULT_RAY_LENGTH 1500.0f

static const Int32 commandSquadSlots[3] = { 1, 2, 3 };
static const Int32 commandKeys[11] = {
   DIK_1, DIK_2, DIK_3, DIK_4, DIK_5, DIK_6,
   DIK_7, DIK_8, DIK_9, DIK_0, DIK_ESCAPE
};

static inline Vector<SSOrderEntry> &commandOrderList(unsigned char general)
{
   return general ? gGeneralOrders : gSquadOrders;
}

static inline Int32 commandActiveSquadCount()
{
   Int32 count = 0;
   if (gCampaignRoster.pilots[1] && gCampaignRoster.pilots[1]->active) ++count;
   if (gCampaignRoster.pilots[2] && gCampaignRoster.pilots[2]->active) ++count;
   if (gCampaignRoster.pilots[3] && gCampaignRoster.pilots[3]->active) ++count;
   return count;
}

//@WRITTEN 0x005291e4 SimGui::HudMtrCommand::HudMtrCommand
HudMtrCommand::HudMtrCommand()
{
   m_options.clear();
   m_options.push_back(OptionInnerBackground);
   m_options.push_back(OptionSolidBackground);
   m_resourceSets[0].extent.set(120, 60);
   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[0].firstBitmapTag = IDBMP_WP_CIRCLE_FILLED;
   profiles[0].padding.set(3, 3);
   profiles[0].minimumWidth = 120;
   profiles[0].maximumWidth = 320;
   profiles[0].unclassified = 2;
   profiles[0].iconYOffset = 3;
   m_resourceSets[1].extent.set(160, 60);
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_resourceSets[1].firstBitmapTag = IDBMP_WP_CIRCLE_FILLED;
   profiles[1].padding.set(5, 4);
   profiles[1].minimumWidth = 160;
   profiles[1].maximumWidth = 560;
   profiles[1].unclassified = 3;
   profiles[1].iconYOffset = 5;
   gSSOrderMenuGeneral = 1;
   gSSOrderMenuActive = 0;
   gSSOrderMenuSquad[ 0 ] = 0;
   gSSOrderMenuSquad[ 1 ] = 0;
   gSSOrderMenuSquad[ 2 ] = 0;
   previousActiveSquadCount = -1;
}

//@WRITTEN 0x00529378 SimGui::HudMtrCommand::onAdd
bool HudMtrCommand::onAdd()
{
   if (!Parent::onAdd()) return false;
   return true;
}

//@WRITTEN 0x00529390 SimGui::HudMtrCommand::onRemove
void HudMtrCommand::onRemove()
{
   gSSOrderMenuActive = 0;
   popCommandActionMap();
   Parent::onRemove();
}

//@WRITTEN 0x005293ac SimGui::HudMtrCommand::setCanvasMeetsMinimumResolution
void HudMtrCommand::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   Parent::setCanvasMeetsMinimumResolution(resolution);
   if (bool(m_resourceSets[m_canvasMeetsMinimumResolution].font)) {
      Vector<SSOrderEntry> &orders = commandOrderList(gSSOrderMenuGeneral);
      Int32 i;
      extent.x = profiles[m_canvasMeetsMinimumResolution].minimumWidth;
      for (i = 0; i < orders.size(); ++i) {
         Int32 width = m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth(orders[i].label) +
#if STARSIEGE_VERSION >= 1004
                       // 1.004 leaves room for the item's number ("8 " in its data)
                       m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth("8 ") +
#endif
                       profiles[m_canvasMeetsMinimumResolution].padding.x * 2;
         if (extent.x < width) extent.x = width;
      }
      if (!gSSOrderMenuGeneral) {
         for (i = 0; i < 3; ++i) {
            if (gSSOrderMenuSquad[i]) {
               CampaignState *pilot = gCampaignRoster.getPilot(commandSquadSlots[i]);
               if (pilot && pilot->name) {
                  Int32 width = m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth(pilot->name) +
                     profiles[m_canvasMeetsMinimumResolution].padding.x * 3 +
                     m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap->getWidth();
                  if (extent.x < width) extent.x = width;
               }
            }
         }
      }
      if (profiles[m_canvasMeetsMinimumResolution].maximumWidth < extent.x)
         extent.x = profiles[m_canvasMeetsMinimumResolution].maximumWidth;
      Int32 displayed = orders.size();
      if (displayed > 10) displayed = 10;
      displayed++;
      extent.y = m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
         profiles[m_canvasMeetsMinimumResolution].padding.y +
         (m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
          profiles[m_canvasMeetsMinimumResolution].padding.y) * displayed + 3;
      if (!gSSOrderMenuGeneral) {
         Int32 selected = 0;
         for (i = 0; i < 3; ++i)
            if (gSSOrderMenuSquad[i]) ++selected;
         extent.y += profiles[m_canvasMeetsMinimumResolution].padding.y +
                     (m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
                      profiles[m_canvasMeetsMinimumResolution].padding.y) * selected;
      }
   }
}

//@WRITTEN 0x00529634 SimGui::HudMtrCommand::onRender
void HudMtrCommand::onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect)
{
   Parent::onRender(surface, offset, updateRect);
   if (m_isShown && (gSSOrderMenuActive || m_isInteractive)) {
      RectI bounds(offset.x + 1, offset.y + 1,
                   offset.x + extent.x - 2, offset.y + extent.y - 2);
      surface->setHazeSource(GFX_HAZE_NONE);
      surface->setShadeSource(GFX_SHADE_NONE);
      surface->setFillMode(GFX_FILL_CONSTANT);
      surface->setAlphaSource(GFX_ALPHA_CONSTANT);
      surface->setConstantAlpha(SS_HUD_OVERLAY_OPACITY);
      if (m_layoutSettings[0] & 2)
         surface->drawRect2d_f(&bounds, HUD_COMMAND_BACKGROUND_COLOR);
      surface->setAlphaSource(GFX_ALPHA_NONE);
      GFXFont *font = m_resourceSets[m_canvasMeetsMinimumResolution].font;
      surface->drawRect2d(&bounds, HUD_COMMAND_BORDER_COLOR);
      Point2I lineStart(bounds.upperL.x, offset.y + font->getHeight() + 4);
      Point2I lineEnd(bounds.lowerR.x, lineStart.y);
      surface->drawLine2d(&lineStart, &lineEnd, HUD_COMMAND_BORDER_COLOR);
      const char *title = SimTagDictionary::getString(
         gSSOrderMenuGeneral ? IDSTR_ISSUE_ORDER : IDSTR_ISSUE_ORDER_TO);
      Point2I position((extent.x - font->getStrWidth(title)) >> 1, 1);
      position += offset;
      surface->drawText_p(font, &position, title);
      if (!gSSOrderMenuActive)
         return;
      position.x = offset.x + profiles[m_canvasMeetsMinimumResolution].padding.x;
      position.y = lineStart.y + profiles[m_canvasMeetsMinimumResolution].padding.y - 3;
      Int32 i;
      if (!gSSOrderMenuGeneral) {
         for (i = 0; i < 3; ++i) {
            if (gSSOrderMenuSquad[i]) {
               CampaignState *pilot = gCampaignRoster.getPilot(commandSquadSlots[i]);
               GFXBitmap *bitmap = m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap;
               Point2I icon(position.x, position.y + profiles[m_canvasMeetsMinimumResolution].iconYOffset);
               surface->drawBitmap2d(bitmap, &icon);
               if (pilot->name)
                  surface->drawText_p(font, &Point2I(position.x + m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap->getWidth() +
                                       profiles[m_canvasMeetsMinimumResolution].padding.x,
                                       position.y), pilot->name);
               position.y += font->getHeight() + profiles[m_canvasMeetsMinimumResolution].padding.y;
            }
         }
         lineStart.y = position.y;
         lineEnd.y = position.y;
         surface->drawLine2d(&lineStart, &lineEnd, HUD_COMMAND_BORDER_COLOR);
         position.y += profiles[m_canvasMeetsMinimumResolution].padding.y;
      }
      Vector<SSOrderEntry> &orders = commandOrderList(gSSOrderMenuGeneral);
      if (selectGlobalNameList(gSSOrderMenuGeneral) <= gSSOrderMenuIndex)
         gSSOrderMenuIndex = 0;
      Int32 first = gSSOrderMenuIndex * HUD_COMMAND_ITEMS_PER_PAGE;
      Int32 last = first + HUD_COMMAND_ITEMS_PER_PAGE;
      if (orders.size() < last) last = orders.size();
      if (orders.size() == 10) last = 10;
      Int32 number = 1;
      char text[256];
      for (i = first; i < last; ++i) {
         sprintf(text, "%d %s", number, orders[i].label);
         surface->drawText_p(font, &position, text);
         position.y += font->getHeight() + profiles[m_canvasMeetsMinimumResolution].padding.y;
         ++number;
         if (number >= 10) number = 0;
      }
      if (orders.size() > 10) {
         sprintf(text, "0 %s", SimTagDictionary::getString(IDSTR_MORE));
         surface->drawText_p(font, &position, text);
         position.y += font->getHeight() + profiles[m_canvasMeetsMinimumResolution].padding.y;
      }
      sprintf(text, "ESC %s", SimTagDictionary::getString(IDSTR_CANCEL));
      surface->drawText_p(font, &position, text);
   }
}

//@WRITTEN 0x00529b2c SimGui::HudMtrCommand::setHudDisplayMode
void HudMtrCommand::setHudDisplayMode(Int32 mode)
{
   switch (mode) {
   case OptionInnerBackground:
      m_layoutSettings[0] = 1;
      saveLayoutSettings();
      return;
   case OptionSolidBackground:
      m_layoutSettings[0] = 2;
      saveLayoutSettings();
      return;
   default:
      Parent::setHudDisplayMode(mode);
      return;
   }
}

//@WRITTEN 0x00529b64 SimGui::HudMtrCommand::getHudDisplayMode
Int32 HudMtrCommand::getHudDisplayMode()
{
   return m_layoutSettings[0] == 2 ? OptionSolidBackground : OptionInnerBackground;
}

//@WRITTEN 0x00529b78 SimGui::HudMtrCommand::onPreRender
void HudMtrCommand::onPreRender()
{
   if (gSSOrderMenuDirty) {
      setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
      setPositionFraction(m_positionFraction);
      gSSOrderMenuDirty = false;
   }
   if (gSSOrderMenuActive && !gSSOrderMenuGeneral) {
      Int32 count = commandActiveSquadCount();
      if (count != previousActiveSquadCount) {
         Int32 page = gSSOrderMenuIndex;
         refreshHud();
         previousActiveSquadCount = commandActiveSquadCount();
         gSSOrderMenuIndex = page;
      }
   }
}

//@WRITTEN 0x00529c78 SimGui::HudMtrCommand::refreshHud
void HudMtrCommand::refreshHud()
{
   gSSOrderMenuIndex = 0;
   if (!gSSOrderMenuGeneral) {
      if (commandActiveSquadCount() == 0) {
         gSSOrderMenuActive = 0;
         gSSOrderMenuSquad[ 0 ] = 0;
         gSSOrderMenuSquad[ 1 ] = 0;
         gSSOrderMenuSquad[ 2 ] = 0;
      }
      for (Int32 i = 0; i < 3; ++i) {
         if (gSSOrderMenuSquad[i]) {
            CampaignState *pilot = gCampaignRoster.getPilot(commandSquadSlots[i]);
            gSSOrderMenuSquad[i] = pilot && pilot->active;
         }
      }
      if (!gSSOrderMenuSquad[ 0 ] && !gSSOrderMenuSquad[ 1 ] && !gSSOrderMenuSquad[ 2 ])
         gSSOrderMenuActive = 0;
   }
   if (gSSOrderMenuActive) {
      Console->setBoolVariable("$Client::InCommandMenu", true);
      buildDefaultActionMap();
   } else {
      Console->setBoolVariable("$Client::InCommandMenu", false);
      popCommandActionMap();
   }
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
}

//@WRITTEN 0x00529dcc SimGui::HudMtrCommand::buildDefaultActionMap
void HudMtrCommand::buildDefaultActionMap()
{
   if (actionMap.size() == 0) {
      actionMap.clear();
      SimInputEvent input;
      input.deviceInst = 0;
      input.fValue = 0.0f;
      input.deviceType = SI_KEYBOARD;
      input.objType = SI_KEY;
      input.action = SI_MAKE;
      input.modifier = 0;
      SimActionEvent action;
      action.action = IDACTION_EXECUTE_ORDER;
      action.fValue = -1.0f;
      for (Int32 i = 0; i < 11; ++i) {
         input.objInst = commandKeys[i];
         action.fValue = float(i);
         actionMap.mapEvent(&input, &action, SimActionFlagValue);
      }
   }
   SimActionHandler::find(manager)->push(this, &actionMap);
}

//@WRITTEN 0x00529ed0 SimGui::HudMtrCommand::popCommandActionMap
void HudMtrCommand::popCommandActionMap()
{
   SimActionHandler::find(manager)->pop(this, &actionMap);
}

//@WRITTEN 0x00529ef4 SimGui::HudMtrCommand::processEvent
bool HudMtrCommand::processEvent(const SimEvent *event)
{
   switch (event->type) {
      case SimActionEventType:
         return handleCommandMenuTarget(static_cast<const SimActionEvent *>(event));
   }
   return Parent::processEvent(event);
}

//@WRITTEN 0x00529f0c SimGui::HudMtrCommand::handleCommandMenuTarget
bool HudMtrCommand::handleCommandMenuTarget(const SimActionEvent *event)
{
   if (event->action != IDACTION_EXECUTE_ORDER)
      return false;
   if (m_isInteractive)
      return false;
   Vector<SSOrderEntry> &orders = commandOrderList(gSSOrderMenuGeneral);
   Int32 choice = Int32(event->fValue);
   if (orders.size() > 10 && choice == HUD_COMMAND_ITEMS_PER_PAGE) {
      ++gSSOrderMenuIndex;
      if (selectGlobalNameList(gSSOrderMenuGeneral) <= gSSOrderMenuIndex)
         gSSOrderMenuIndex = 0;
      return true;
   }
   if (orders.size() <= 10) gSSOrderMenuIndex = 0;
   if (choice != HUD_COMMAND_CANCEL_INDEX) {
      Int32 index = gSSOrderMenuIndex * HUD_COMMAND_ITEMS_PER_PAGE;
      index += choice;
      if (index >= orders.size()) return false;
      setOrderTarget(orders[index]);
   }
   Console->setBoolVariable("$Client::InCommandMenu", false);
   gSSOrderMenuSquad[ 0 ] = 0;
   gSSOrderMenuSquad[ 1 ] = 0;
   gSSOrderMenuSquad[ 2 ] = 0;
   gSSOrderMenuActive = 0;
   popCommandActionMap();
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
   return true;
}

//@WRITTEN 0x0052a02c SimGui::HudMtrCommand::selectGlobalNameList
Int32 HudMtrCommand::selectGlobalNameList(unsigned char general)
{
   Vector<SSOrderEntry> &list = commandOrderList(general);
   Int32 pages = list.size() / HUD_COMMAND_ITEMS_PER_PAGE;
   if (list.size() % HUD_COMMAND_ITEMS_PER_PAGE) ++pages;
   return pages;
}

//@WRITTEN 0x0052a060 SimGui::HudMtrCommand::setOrderTarget
void HudMtrCommand::setOrderTarget(const SSOrderEntry &entry)
{
   SimNetObject *target = dynamic_cast<SimNetObject *>(m_watchedVehicle->getTrackedTarget());
   Console->setIntVariable("$Order::Target", target ? Int32(target->getNetIndex()) : -1);
   SimContainer *root = dynamic_cast<SimContainer *>(manager->findObject(SimRootContainerId));
   SimContainerQuery query;
   query.id = m_watchedVehicle->getId();
   query.type = UInt32(-1);
   query.mask = HUD_COMMAND_TARGET_MASK;
   TMat3F transform;
   m_watchedVehicle->computeAimedMountWorldTransform(&transform);
   query.box.fMin = transform.p;
   Point3F reach(0.0f, HUD_COMMAND_RAY_LENGTH, 0.0f);
   m_mul(reach, transform, &query.box.fMax);
   SimCollisionInfo collision;
   Point3F point;
   if (root->findLOS(query, &collision, SimCollisionImageQuery::Normal)) {
      m_mul(collision.surfaces[0].position, collision.surfaces.tWorld, &point);
   } else {
      Point3F fallback(0.0f, Console->getFloatVariable("$Order::LosDefaultLen", HUD_COMMAND_DEFAULT_RAY_LENGTH), 0.0f);
      m_mul(fallback, transform, &point);
   }
   Console->setFloatVariable("$Order::PosX", point.x);
   Console->setFloatVariable("$Order::PosY", point.y);
   ESNavMarker *marker = m_watchedVehicle->refreshOrderTargetEntry();
   if (marker) {
      Console->setBoolVariable("$Order::NavPosSet", true);
      Point3F navPosition = marker->getTransform().p;
      Console->setFloatVariable("$Order::NavPosX", navPosition.x);
      Console->setFloatVariable("$Order::NavPosY", navPosition.y);
   } else {
      Console->setBoolVariable("$Order::NavPosSet", false);
   }
   Console->evaluate("focusServer();", true, 0, 0);
   if (gSSOrderMenuGeneral) {
      Console->evaluate(entry.execStr, true, 0, 0);
   } else {
      for (Int32 i = 0; i < 3; ++i) {
         if (gSSOrderMenuSquad[i]) {
            Console->evaluatef("$Order::Recipient = \"PlayerSquad\\\\squadmate%d\";", i + 1);
            Console->evaluate(entry.execStr, true, 0, 0);
         }
      }
   }
   Console->evaluate("focusClient();", true, 0, 0);
}

}

//@ 0x0052a33c
void setNameInList( const char *label, const char *execStr, bool general )
{
   removeNameFromList( label, general );

   SSOrderEntry entry;
   entry.label   = stringTable.insert( label,   false );
   entry.execStr = stringTable.insert( execStr, false );

   if( general )
      gGeneralOrders.push_back( entry );
   else
      gSquadOrders.push_back( entry );

   gSSOrderMenuDirty = true;
}

//@ 0x0052a410
void removeNameFromList( const char *label, bool general )
{
   StringTableEntry name = stringTable.insert( label, false );
   Vector<SSOrderEntry> &list = general ? gGeneralOrders : gSquadOrders;

   for( int i = 0; i < list.size(); i++ )
   {
      if( list[i].label != name )
         continue;

      list.erase( i );

      gSSOrderMenuIndex = 0;
      gSSOrderMenuDirty = true;
      break;
   }
}
