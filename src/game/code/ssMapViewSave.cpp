#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "simGame.h"
#include <simTerrain.h>
#include <ssHudControls.h>
#include <ssHudMapView.h>
#include <ssShellControls.h>
#include <ssTeamRelation.h>
#include <ssSensorNet.h>
#include <ssOnAddInit.h>
#include <ssVehicleDefClasses.h>
#include <r_clip.h>
#include <turret.h>
#include <soundFX.h>
#include <esNavMarker.h>
#include <FearPlayerPSC.h>
#include <ssCampaignSquadState.h>
#include <ssTeamBalance.h>
#include <ssWeaponArray.h>
#include <ssVehicleOrder.h>



// m_qsort's comparator for the map icons: objects that are map markers draw first, then shapes (0x1000), then the rest;
// icons of one object type are equal.
namespace SimGui
{

enum MapEdge                      // Icon::mapBoundsFlags: which edges of the 0..1024 map the icon is at or past
{
   MapEdgeLeft = 1,
   MapEdgeRight = 2,
   MapEdgeTop = 4,
   MapEdgeBottom = 8
};

enum LabelAnchor                  // where a contact's label sits against its icon (computeMapIconAnchor)
{
   AnchorRight = 0,
   AnchorLowerRight = 1,
   AnchorBelow = 2,
   AnchorLowerLeft = 3,
   AnchorLeft = 4,
   AnchorUpperLeft = 5,
   AnchorAbove = 6,
   AnchorUpperRight = 7
};

enum MapOrderType                 // getCurrentOrderType: what a click would do (help tag, cursor, issueOrder)
{
   OrderCommand = 0,
   OrderCannotSelect = 1,
   OrderDropNavMarker = 2,
   OrderGoto = 3,
   OrderJoinFormation = 4,
   OrderDefend = 5,
   OrderAttack = 6,
   OrderNone = 7
};

//@WRITTEN 0x0050f5d0 compareMapIconDrawOrder
int _USERENTRY compareMapIconDrawOrder(const void *a, const void *b)
{
   const HudMapView::Icon *left = (const HudMapView::Icon *)a;
   UInt32 typeA = left->mapFilterFlags;
   UInt32 typeB = ((const HudMapView::Icon *)b)->mapFilterFlags;
   if (typeA == typeB)
      return 0;
   Int32 rankA = 2;
   if (typeA & SSStaticShapeObjectType)
      rankA = 1;
   if (typeA & SSNavMarkerObjectType)
      rankA = 0;
   Int32 rankB = 2;
   if (typeB & SSStaticShapeObjectType)
      rankB = 1;
   if (typeB & SSNavMarkerObjectType)
      rankB = 0;
   if (rankA > rankB)
      return 1;
   if (rankA < rankB)
      return -1;
   return 0;
}

}

//---------------------------------------------------------------------------------------------------------------------------------------------
// The map view's state: sixteen 256x256 8-bit bitmaps (a 4x4 tiling of the terrain), built once and refilled on every call.  File statics here: no
// other recovered routine reads them yet (the minimap's draw is unrecovered).
//---------------------------------------------------------------------------------------------------------------------------------------------
// The palette key the map's terrain bitmaps carry, and the key the overlay looks up in the world palette to find its grid colour.
#define SS_HUD_MAP_TERRAIN_PALETTE_KEY 0x7bb
static bool       sMapBuilt = false;
// The map's "show everything" switch, Gui::MapCheat: buildMapObjectList refreshes it from the console on every rebuild, and the
// contact collector then labels every contact from its own team's point of view.
static bool       sMapCheatEnabled = false;
static GFXBitmap *sMapBitmaps[ 4 ][ 4 ] = { 0 };
static float      sMapMin = 0.0f;
static float      sMapMax = 10000.0f;

// The world-bounds read: an inline returning the pair by value (the local, its return copy, then the caller's copy: three copies).
static inline Point2F getWorldBounds()
{
   Point2F r;
   r.x = gServerSettings.worldBoundsX;
   r.y = gServerSettings.worldBoundsY;
   return r;
}

static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

// Fills o1, o2, o3 with the quarter-steps from a toward b (the next one on from o3 would be b).
#define LERP4( a, b, o1, o2, o3 ) \
   step = ( b - a ) * 0.25f; \
   o1 = step + a; \
   o2 = step + o1; \
   o3 = step + o2;


#define SS_HUD_MAP_ZOOM_LEVEL_COUNT 8
#define SS_HUD_MAP_MAX_ZOOM_LEVEL (SS_HUD_MAP_ZOOM_LEVEL_COUNT - 1)
#define SS_HUD_MAP_SCALE_STEP_FRACTION 0.25f
#define SS_HUD_MAP_DEFAULT_CENTER_COORD 512.0f
#define SS_HUD_MAP_DEFAULT_ZOOM_LEVEL 3
// Each of the sixteen terrain tile bitmaps is 256 map units square.
#define SS_HUD_MAP_TILE_SIZE 256.0f
// The icon category the map will not select (it plays the reject sound instead), and that sound's tag.
#define SS_HUD_MAP_NOT_SELECTABLE_CATEGORY 5
// The map covers 1024 x 1024 world cells at scale 1.0; the control's extent is that times the current scale.
#define SS_HUD_MAP_BASE_EXTENT 1024.0f
// The zoom animation advances one step per this many seconds; the object list is rebuilt this often.
#define SS_HUD_MAP_ZOOM_STEP_INTERVAL 0.05f
#define SS_HUD_MAP_OBJECT_LIST_INTERVAL 0.33f
// onAdd gives the control this extent before the first onWake resizes it (1024 cells at scale 1.0, as an integer).
#define SS_HUD_MAP_INITIAL_EXTENT 1024
#define SS_HUD_MAP_DEFAULT_CENTER_CATEGORY 0

namespace SimGui
{

// Original table, read as eight float entries by stepMapZoomLevel.
static const float kHudMapScaleByLevel[SS_HUD_MAP_ZOOM_LEVEL_COUNT] = {
   0.30f, 0.44f, 0.66f, 1.0f, 1.5f, 2.25f, 3.375f, 5.0625f
};

// The map point shown at the view's centre: the parent's half extent less the view position, over the scale.
inline Point2F HudMapView::mapCenterFromViewOffset(Point2I half)
{
   Point2I centered = half;
   centered -= position;
   Point2F center(static_cast<float>(centered.x) / m_mapScale, static_cast<float>(centered.y) / m_mapScale);
   return center;
}

// A map point in the parent's cells: its cell at the current scale, offset by the view position.
inline Point2I HudMapView::parentCellFromMapPoint(Point2F map)
{
   Point2I cell(static_cast<Int32>(map.x * m_mapScale), static_cast<Int32>(map.y * m_mapScale));
   cell += position;
   return cell;
}

// The world-to-map conversion inlined by getContactScreenPosition: x runs east, y is flipped against the world origin, both in eighths.
// The original conversion is two inline layers: the caller-facing one takes the world point first, and the layer
// below it takes the world bounds first (its parameter copies are made in that order).
static inline Point2F mapPointFromWorldBounds(Point2F origin, Point2F world)
{
   world.x -= origin.x;
   world.y = origin.y - world.y;
   world.x *= 0.125f;
   world.y *= 0.125f;
   return world;
}

static inline Point2F mapPointFromWorld(Point2F world, Point2F origin)
{
   return mapPointFromWorldBounds(origin, world);
}

//@WRITTEN 0x0050f634 SimGui::HudMapView::HudMapView
HudMapView::HudMapView()
{
   m_zoomLevel = SS_HUD_MAP_DEFAULT_ZOOM_LEVEL;
   m_mapScale = 1.0f;
   m_targetMapScale = 1.0f;
   m_zoomAnimating = false;
   m_draggingMap = false;
   m_positionNeedsUpdate = false;
   m_hoveredMapIcon = 0;
   m_selectedMapIcon = 0;
   m_contactLabelBucketMode = false;
}

//@WRITTEN 0x0050f750 SimGui::HudMapView::getContactScreenPosition
bool HudMapView::getContactScreenPosition(Icon *icon, SimObject *obj, UInt32 category)
{
   icon->ownerObjectId = obj->getId();
   icon->mapFilterFlags = obj->getType();
   SimObjectTransformQuery transformQuery;
   if (!obj->processQuery(&transformQuery))
      return false;
   icon->worldPosition.set(transformQuery.tmat.p.x, transformQuery.tmat.p.y);
   icon->mapPosition = mapPointFromWorld(icon->worldPosition, Point2F(gServerSettings.worldBoundsX, gServerSettings.worldBoundsY));
   icon->screenPosition = screenCellFromMapPoint(icon->mapPosition);
   icon->displayTag = 0;
   icon->requestedLabelAnchor = 9;
   icon->selectedLabelAnchor = 0;
   icon->labelPosition.set(0, 0);
   icon->labelExtent.set(0, 0);
   icon->sensorRange = 0;
   icon->unclassifiedIconByte = 0;
   icon->teamMask = 0;
   SSSensorQuery sensorQuery;
   sensorQuery.type = SS_SN_QUERY_TYPE_SENSOR;
   sensorQuery.ecmScale = sensorQuery.diffuserScale = 0.0f;
   if (obj->processQuery((SimQuery *)&sensorQuery))
      icon->teamMask = sensorQuery.teamMask;
   icon->hasSpecialMapAttribute = 0;
   if (icon->mapFilterFlags & SSTankObjectType) {
      Vehicle *vehicle = (Vehicle *)obj;
      if (vehicle->vehicleDefinition->restricted) {
         icon->mapFilterFlags &= ~SSTankObjectType;
         icon->hasSpecialMapAttribute = 1;
      }
   }
   icon->recordCategory = category;
   icon->mapBoundsFlags = 0;
   if (icon->mapPosition.x <= 0.0f)
      icon->mapBoundsFlags |= MapEdgeLeft;
   if (icon->mapPosition.y <= 0.0f)
      icon->mapBoundsFlags |= MapEdgeTop;
   if (icon->mapPosition.x >= 1024.0f)
      icon->mapBoundsFlags |= MapEdgeRight;
   if (icon->mapPosition.y >= 1024.0f)
      icon->mapBoundsFlags |= MapEdgeBottom;
   if (icon->mapBoundsFlags != 0 && icon->recordCategory == 5)
      return false;
   icon->iconBitmap = 0;
   icon->alternateIconBitmap = 0;
   icon->hitTestMode = 0;
   return true;
}

//@WRITTEN 0x0050f9bc SimGui::HudMapView::selectContactArtByKind
void HudMapView::selectContactArtByKind(Icon *icon)
{
   if (icon->mapBoundsFlags != 0)
      selectContactBitmapForType(icon);
   else
      selectContactIconIndex(icon);
}

//@WRITTEN 0x0050f9d0 SimGui::HudMapView::selectContactIconIndex
void HudMapView::selectContactIconIndex(Icon *icon)
{
   Int32 idx = (icon->teamMask == 0) ? 4 : bitMaskToIndex((UInt8)icon->teamMask);
   if (icon->mapFilterFlags & SSHercObjectType) {
      icon->iconBitmap = m_iconHerc->getBitmap(idx);
      icon->alternateIconBitmap = m_iconHercHigh->getBitmap(idx);
   }
   else if (icon->mapFilterFlags & SSTankObjectType) {
      icon->iconBitmap = m_iconTank->getBitmap(idx);
      icon->alternateIconBitmap = m_iconTankHigh->getBitmap(idx);
   }
   else if (icon->mapFilterFlags & SSFlyerObjectType) {
      icon->iconBitmap = m_iconFlyer->getBitmap(idx);
      icon->alternateIconBitmap = m_iconFlyerHigh->getBitmap(idx);
   }
   else if (icon->mapFilterFlags & StaticShape::TurretTypeMask) {
      icon->iconBitmap = m_iconTurret->getBitmap(idx);
      icon->alternateIconBitmap = icon->iconBitmap;
   }
   else if (icon->hasSpecialMapAttribute) {
      icon->iconBitmap = m_iconDrone->getBitmap(idx);
      icon->alternateIconBitmap = icon->iconBitmap;
   }
   else if (icon->mapFilterFlags & SSNavMarkerObjectType) {
      icon->iconBitmap = m_iconNav->getBitmap(idx);
      icon->alternateIconBitmap = icon->iconBitmap;
   }
}

//@WRITTEN 0x0050fcd0 SimGui::HudMapView::selectContactBitmapForType
void HudMapView::selectContactBitmapForType(Icon *icon)
{
   Int32 base = 0;
   switch (icon->teamMask) {
      case TeamMaskYellow: base += 0; break;
      case TeamMaskBlue: base += 6; break;
      case TeamMaskRed: base += 0xc; break;
      case TeamMaskPurple: base += 0x12; break;
      case 0: base += 0x18; break;
   }
   Int32 halfWidth = m_iconOutOfRange->getBitmap(0)->width >> 1;
   Int32 halfHeight = m_iconOutOfRange->getBitmap(0)->height >> 1;
   switch (icon->mapBoundsFlags) {
      case MapEdgeLeft:
         icon->hitTestMode = GFX_FLIP_X;
         icon->screenPosition.x = halfWidth;
         base += 2;
         break;
      case MapEdgeRight:
         base += 2;
         icon->screenPosition.x = extent.x - halfWidth - 1;
         break;
      case MapEdgeTop:
         base += 0;
         icon->screenPosition.y = halfHeight;
         break;
      case MapEdgeBottom:
         icon->hitTestMode = GFX_FLIP_Y;
         {
            // The original build reads the control height before the (zero) base step, then subtracts.
            Int32 bottom = extent.y;
            base += 0;
            icon->screenPosition.y = bottom - halfHeight - 1;
         }
         break;
      case MapEdgeLeft | MapEdgeTop:
         icon->hitTestMode = GFX_FLIP_X;
         base += 1;
         icon->screenPosition.set(halfWidth, halfHeight);
         break;
      case MapEdgeLeft | MapEdgeBottom:
         icon->hitTestMode = GFX_FLIP_XY;
         base += 1;
         icon->screenPosition.set(halfWidth, extent.y - halfHeight - 1);
         break;
      case MapEdgeRight | MapEdgeTop:
         base += 1;
         icon->screenPosition.set(extent.x - halfWidth - 1, halfHeight);
         break;
      case MapEdgeRight | MapEdgeBottom:
         icon->hitTestMode = GFX_FLIP_Y;
         base += 1;
         icon->screenPosition.set(extent.x - halfWidth - 1, extent.y - halfHeight - 1);
         break;
   }
   icon->iconBitmap = m_iconOutOfRange->getBitmap(base);
   base += 3;
   icon->alternateIconBitmap = m_iconOutOfRange->getBitmap(base);
}

// The sensor range in world units to map units: the map is one eighth of a world unit per pixel at 1024 pixels (inlined by value in the collector).
static inline float mapUnitsFromSensorRange(float range)
{
   range *= 0.0001220703125f;
   range *= 1024.0f;
   return range;
}

static inline SimContainer *findRootContainer(SimManager *m)
{
   return static_cast<SimContainer *>(m->findObject(SimRootContainerId));
}

//@WRITTEN 0x0050ff64 SimGui::HudMapView::findMapRecordByOwner
HudMapView::Icon *HudMapView::findMapRecordByOwner(UInt32 ownerObjectId)
{
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_icons[i].ownerObjectId == ownerObjectId)
         return &m_icons[i];
   }
   return 0;
}

//@WRITTEN 0x0050ff98 SimGui::HudMapView::removeMapRecordByOwner
void HudMapView::removeMapRecordByOwner(UInt32 ownerObjectId)
{
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (ownerObjectId == m_icons[i].ownerObjectId) {
         m_icons.erase(i);
         return;
      }
   }
}

//@WRITTEN 0x00510000 SimGui::HudMapView::updateHoverSelection
void HudMapView::updateHoverSelection(bool force, Point2I point)
{
   if (!force && m_lastHoverQueryPoint == point)
      return;
   m_lastHoverQueryPoint = point;
   m_hoveredMapIcon = 0;
   if (m_icons.size() == 0)
      return;

   for (Int32 i = m_icons.size() - 1; i >= 0; --i) {
      GFXBitmap *bitmap = 0;
      if (m_icons[i].mapFilterFlags & SSStaticShapeObjectType)
         continue;
      Point2I delta(point.x - m_icons[i].screenPosition.x, point.y - m_icons[i].screenPosition.y);
      if (abs(delta.x) > 10 || abs(delta.y) > 10)
         continue;
      if (abs(delta.x) < 3 && abs(delta.y) < 3) {
         m_hoveredMapIcon = &m_icons[i];
         break;
      }
      if (bitmap == 0) {
         if (m_icons[i].mapFilterFlags & SSHercObjectType)
            bitmap = m_iconHerc->getBitmap(0);
         if (m_icons[i].mapFilterFlags & SSTankObjectType)
            bitmap = m_iconTank->getBitmap(0);
         if (m_icons[i].mapFilterFlags & SSFlyerObjectType)
            bitmap = m_iconFlyer->getBitmap(0);
         if (m_icons[i].mapFilterFlags & StaticShape::TurretTypeMask)
            bitmap = m_iconTurret->getBitmap(0);
         if (m_icons[i].mapFilterFlags & SSNavMarkerObjectType)
            bitmap = m_iconNav->getBitmap(0);
         if (m_icons[i].hasSpecialMapAttribute)
            bitmap = m_iconDrone->getBitmap(0);
      }
      if (bitmap) {
         delta.x += bitmap->width >> 1;
         delta.y += bitmap->height >> 1;
         if (hitTestMapCell(bitmap, m_icons[i].hitTestMode, delta)) {
            m_hoveredMapIcon = &m_icons[i];
            break;
         }
      }
   }

   if (m_hoveredMapIcon == 0) {
      for (Int32 i = 0; i < m_iconPointers.size(); ++i) {
         RectI labelRect;
         labelRect.upperL = m_iconPointers[i]->labelPosition;
         labelRect.lowerR = m_iconPointers[i]->labelPosition;
         labelRect.lowerR += m_iconPointers[i]->labelExtent;
         if (point.x >= labelRect.upperL.x && point.x <= labelRect.lowerR.x
             && point.y >= labelRect.upperL.y && point.y <= labelRect.lowerR.y) {
            m_hoveredMapIcon = m_iconPointers[i];
            break;
         }
      }
   }
   setUpdate();
}

//@WRITTEN 0x005103e0 SimGui::HudMapView::hitTestMapCell
bool HudMapView::hitTestMapCell(GFXBitmap *bitmap, Int32 mode, Point2I cell)
{
   if (cell.x < 0 || cell.y < 0 || cell.x >= bitmap->width || cell.y >= bitmap->height)
      return false;
   Int32 offset;
   switch (mode) {
      case GFX_FLIP_X:  offset = bitmap->width - cell.x + cell.y * bitmap->stride - 1; break;
      case GFX_FLIP_Y:  offset = (bitmap->height - cell.y - 1) * bitmap->stride + cell.x; break;
      case GFX_FLIP_XY:  offset = bitmap->width - cell.x + (bitmap->height - cell.y - 1) * bitmap->stride - 1; break;
      default: offset = cell.y * bitmap->stride + cell.x; break;
   }
   if (bitmap->pBits[offset])
      return true;
   return false;
}

//@WRITTEN 0x0051046c SimGui::HudMapView::stepMapZoomLevel
void HudMapView::stepMapZoomLevel(bool zoomIn)
{
   if (zoomIn) {
      if (m_zoomLevel >= SS_HUD_MAP_MAX_ZOOM_LEVEL)
         return;
      ++m_zoomLevel;
      if (m_zoomLevel >= SS_HUD_MAP_ZOOM_LEVEL_COUNT)
         m_zoomLevel = SS_HUD_MAP_MAX_ZOOM_LEVEL;
   } else {
      if (m_zoomLevel == 0)
         return;
      --m_zoomLevel;
      if (m_zoomLevel < 0)
         m_zoomLevel = 0;
   }

   m_targetMapScale = kHudMapScaleByLevel[m_zoomLevel];
   m_zoomAnimating = true;
   m_mapScaleStep = (m_targetMapScale - m_mapScale) * SS_HUD_MAP_SCALE_STEP_FRACTION;
   m_lastZoomUpdateTime = getManager()->getCurrentTime();

   m_mapCenter = mapCenterFromViewOffset(Point2I(getParent()->extent.x / 2, getParent()->extent.y / 2));
}

//@WRITTEN 0x005105b4 SimGui::HudMapView::parentResized
void HudMapView::parentResized(const Point2I &, const Point2I &)
{
   m_positionNeedsUpdate = true;
}

//@WRITTEN 0x005105bc SimGui::HudMapView::centerMapViewOnObject
void HudMapView::centerMapViewOnObject()
{
   Point2I mapCenterInControl = parentCellFromMapPoint(m_mapCenter);
   mapCenterInControl -= position;
   position.set(getParent()->extent.x / 2 - mapCenterInControl.x, getParent()->extent.y / 2 - mapCenterInControl.y);
}

//@WRITTEN 0x00510674 SimGui::HudMapView::applyMapViewPosition
void HudMapView::applyMapViewPosition()
{
   resize(position, extent);
   if (parent->extent.x > extent.x)
      position.x = (parent->extent.x - extent.x) / 2;
   if (parent->extent.y > extent.y)
      position.y = (parent->extent.y - extent.y) / 2;
   updateHoverSelection(true, globalToLocalCoord(root->getCursorPos()));
   setUpdate();
}

//@WRITTEN 0x00510728 SimGui::HudMapView::clearSelectedMapIcon
void HudMapView::clearSelectedMapIcon()
{
   m_selectedMapIcon = 0;
}


//@WRITTEN 0x00510734 SimGui::HudMapView::recomputeMapItemScreenPositions
void HudMapView::recomputeMapItemScreenPositions()
{
   Int32 i;
   for (i = 0; i < m_icons.size(); i++)
      m_icons[i].screenPosition = screenCellFromMapPoint(m_icons[i].mapPosition);
   for (i = 0; i < m_iconPointers.size(); i++)
      m_iconPointers[i]->labelPosition = computeMapIconAnchor(m_iconPointers[i], m_iconPointers[i]->selectedLabelAnchor);
}

//@WRITTEN 0x00510818 SimGui::HudMapView::collectSensorContactForMap
void HudMapView::collectSensorContactForMap(Icon *icon, SimObject *obj, UInt8 viewerTeam)
{
   // Stable build (client crash dump, a client joining the 192 AI server while the map view loaded): stock 1.004
   // took the casts below for granted. The sensor-contact caller finds the object by the contact's id (worldManager->findObject) and
   // checks only the contact's own type flags, so the object found can be of another class (crash: dynamic_cast<Vehicle *> gave NULL,
   // read of NULL+0xa64 in Sensor::recordModeRange). An object that is neither class keeps the icon's defaults.
#line 533
   if (obj->getType() & StaticShape::TurretTypeMask) {
      Turret *turret = dynamic_cast<Turret *>(obj);
      if (!turret)
         return;
#line 535
      float range = turret->sensorRecord.recordModeRange();
      if (range > turret->acquireRange)
         range = turret->acquireRange;
      icon->sensorRange = mapUnitsFromSensorRange(range);
   }
   else {
      Vehicle *vehicle = dynamic_cast<Vehicle *>(obj);
      if (!vehicle)
         return;
#line 542
      float range = vehicle->sensorRecord.recordModeRange();
      if (vehicle->pilotRecord && vehicle->pilotRecord->aiFactors[SS_PILOT_AI_activateDist] < range)
         range = vehicle->pilotRecord->aiFactors[SS_PILOT_AI_activateDist];
      icon->sensorRange = mapUnitsFromSensorRange(range);
      const char *name = vehicle->getDisplayName(sMapCheatEnabled ? icon->teamMask : viewerTeam);
      if (name)
         icon->displayTag = stringTable.insert(name, false);
   }
}

//@WRITTEN 0x00510960 SimGui::HudMapView::findNearestContainerForTask
void HudMapView::findNearestContainerForTask(Vehicle *task)
{
   // Stable build (memstar mapviewRenderFix, ExeFixes.cpp:1908, 1.004 0x512ea8 in fn 0x512df8 = this function): there is no control
   // object while the player has no vehicle; the retail code read task->getId() and task->team from the null pointer. With no task
   // there is no nearest container to add, so nothing is done (the caller already copes with a null control object).
   if (!task)
      return;
#line 555
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if ((m_icons[i].mapFilterFlags & SimVehicleObjectType) && teamsHostile(m_icons[i].teamMask, (UInt8) task->team)
          && m_icons[i].ownerObjectId != task->getId())
         return;
   }
   SimContainer *root = static_cast<SimContainer *>(getManager()->findObject(SimRootContainerId));
   SimContainerQuery query;
   SimContainerList list;
   query.id = task->getId();
   query.type = (UInt32) -1;
   query.mask = 0x200;
   query.detail = 0;
   query.box.fMin.set(-1000000.0f, -1000000.0f, -1000000.0f);
   query.box.fMax.set(1000000.0f, 1000000.0f, 1000000.0f);
   root->findIntersections(query, &list);
   float nearestDistance = 99999997952.0f;
   Vehicle *nearest = 0;
   for (SimContainer **it = list.begin(); it != list.end(); it++) {
      Vehicle *other = (Vehicle *) *it;
      BitSet32 type = other->getType();
      if (type & SSDestroyedVehicleObjectType)
         continue;
      if (other->isRemoved())
         continue;
      if (!teamsHostile((UInt8) other->team, (UInt8) task->team))
         continue;
      if (other == task)
         continue;
      Point3F offset = other->transform.p - task->transform.p;
      float distance = m_dot(offset, offset);
      if (distance < nearestDistance) {
         nearestDistance = distance;
         nearest = other;
      }
   }
   if (nearest) {
      Icon icon;
      getContactScreenPosition(&icon, nearest, 5);
      collectSensorContactForMap(&icon, nearest, (UInt8) task->team);
      m_icons.push_back(icon);
   }
}



// The map-to-world conversion (the inverse of mapPointFromWorld), inlined by the object-list query box: the origin plus eight world units a map unit.
static inline Point2F worldPointFromMap(Point2F map, Point2F origin)
{
   Point2F world = map;
   world.x *= 8.0f;
   world.y *= 8.0f;
   world.x += origin.x;
   world.y = origin.y - world.y;
   return world;
}

// 3,842 B. Rebuilds the map's icon list (called from onPreRender every refresh and from onAdd):
//   * the squad: the local player's control object (or, in a loaded save game, the four squad objects) become icons, each with its sensor range, and the
//     sensor contacts each one tracks become icons of their own when they lie within that range;
//   * the world: every container in the map's bounds that is not a sensor-visible vehicle is an icon too (the cheat switch or the team rules decide
//     which vehicles), markers carry their own team and name;
//   * the list is sorted for drawing, the previously selected icon is re-found by owner, and the label placement is rerun.
// The object types the map lists as sensor contacts (bits 15, 21, 23 and 25), tested on a blip's flags at
// on a container object's type in the world pass.
#define SS_MAP_CONTACT_OBJECT_TYPES  0x02a08000UL

//@WRITTEN 0x00510c04 SimGui::HudMapView::buildMapObjectList
void HudMapView::buildMapObjectList()
{
   sMapCheatEnabled = Console->getBoolVariable("Gui::MapCheat", false);
   SimManager *worldManager = SimGame::get()->getManager(!gCampaignRoster.saveGameLoaded ? SimGame::CLIENT : SimGame::SERVER);
   SimContainer *root = static_cast<SimContainer *>(worldManager->findObject(SimRootContainerId));
   m_contactLabelBucketMode = false;
   m_iconPointers.clear();
   Vector<Icon> previousIcons;
   collectActiveMapRecords(previousIcons);
   bool hadSelection = m_selectedMapIcon != 0;
   Icon selected;
   if (hadSelection)
      selected = *m_selectedMapIcon;
   m_icons.setSize(0);
   UInt32 viewerTeam = 0;
   PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>(manager->findObject(PlayerPSCId));
   Vehicle *controlObject = psc->ssGetControlObject();
   Icon icon;
   Int32 i;
   SimObject *found;
   const char *name;
   // the four map-visible squad objects (the player first), the world time of the previous squad
   // sensor refresh: function statics, their strings pooled after "Gui::MapCheat".
   static const char *sMapSquadObjectNames[4] =
      { "playerSquad\\player", "playerSquad\\squadmate1", "playerSquad\\squadmate2", "playerSquad\\squadmate3" };
   static SimTime sMapPreviousSensorTime = 0;
   for (i = 0; i < 4; ++i) {
      Vehicle *squadObject = dynamic_cast<Vehicle *>(worldManager->findObject(sMapSquadObjectNames[i]));
      if (i == 0) {
         if (gCampaignRoster.saveGameLoaded && !squadObject)
            continue;
         if (!controlObject)
            continue;
      }
      else if (!squadObject || !gCampaignRoster.saveGameLoaded)
         continue;
      getContactScreenPosition(&icon, !gCampaignRoster.saveGameLoaded ? controlObject : squadObject, i);
      if (icon.mapFilterFlags & SSDestroyedVehicleObjectType)
         continue;
      if (findMapRecordByOwner(icon.ownerObjectId))
         removeMapRecordByOwner(icon.ownerObjectId);
      bool sensorActive;
      if (i == 0) {
         viewerTeam = icon.teamMask;
         sensorActive = controlObject->sensorRecord.boundComponentId() && !controlObject->sensorRecord.isDisabled();
         icon.sensorRange = sensorActive ? mapUnitsFromSensorRange(controlObject->sensorRecord.recordModeRange()) : 0.0f;
         icon.unclassifiedIconByte = controlObject->sensorRecord.getMode() == 0;
         if (gCampaignRoster.saveGameLoaded) {
            SimTime elapsed = manager->getCurrentTime() - sMapPreviousSensorTime;
            sMapPreviousSensorTime = manager->getCurrentTime();
            if (sensorActive) {
               float value = SS_HUDPREF_RANGE_DEFAULT;
               float lo = SS_HUDPREF_RANGE_MIN;
               float hi = SS_HUDPREF_RANGE_MAX;
               squadObject->sensorRecord.detailScale = max(lo, min(value, hi));
               if (!squadObject->sensorRecord.updateContacts(squadObject, 0, squadObject->transform.p, elapsed))
                  squadObject->sensorRecord.refreshTrackedObjectPositions(squadObject);
            }
         }
         else
            squadObject = controlObject;
      }
      else {
         sensorActive = squadObject->sensorRecord.boundComponentId() && !squadObject->sensorRecord.isDisabled();
         icon.sensorRange = sensorActive ? mapUnitsFromSensorRange(squadObject->sensorRecord.recordModeRange()) : 0.0f;
         icon.unclassifiedIconByte = squadObject->sensorRecord.getMode() == 0;
         m_contactLabelBucketMode = true;
      }
      name = squadObject->getDisplayName(icon.teamMask);
      if (name)
         icon.displayTag = stringTable.insert(name, false);
      m_icons.push_back(icon);
      Icon stored = icon;
      if (sensorActive) {
         Vector<Sensor::Blip> &contacts = squadObject->sensorRecord.contacts;
         for (Int32 c = 0; c < contacts.size(); ++c) {
            // the original inline BitSet32::test hands back a byte, not the UInt32 the
            // header's test() returns, so the any-bit test is spelt out with a byte result.
            if (!UInt8((UInt32(contacts[c].objectFlags) & SS_MAP_CONTACT_OBJECT_TYPES) != 0))
               continue;
            found = worldManager->findObject(contacts[c].objectId);
            if (!found)
               continue;
            if (!getContactScreenPosition(&icon, found, 5))
               continue;
            if (icon.mapFilterFlags & SSDestroyedVehicleObjectType)
               continue;
            if (findMapRecordByOwner(icon.ownerObjectId))
               continue;
            if (m_dist(icon.mapPosition, stored.mapPosition) > stored.sensorRange)
               continue;
            collectSensorContactForMap(&icon, found, viewerTeam);
            m_icons.push_back(icon);
         }
      }
   }

   SimContainerQuery query;
   query.id = 0;
   query.type = (UInt32) -1;
   query.mask = 0xa0000;
   Point2F nearCorner = worldPointFromMap(Point2F(0.0f, 0.0f), Point2F(getWorldBounds()));
   Point2F farCorner = worldPointFromMap(Point2F(1024.0f, 1024.0f), Point2F(getWorldBounds()));
   query.box.fMin.set(nearCorner.x, farCorner.y, sMapMin - 1000.0f);
   query.box.fMax.set(farCorner.x, nearCorner.y, sMapMax + 1000.0f);
   SimContainerList list;
   root->findIntersections(query, &list);
   for (i = 0; i < list.size(); ++i) {
      if (list[i]->isRemoved())
         continue;
      if (!getContactScreenPosition(&icon, list[i], 5))
         continue;
      if (findMapRecordByOwner(icon.ownerObjectId))
         continue;
      if (icon.mapFilterFlags & SSDestroyedVehicleObjectType)
         continue;
      if ((icon.mapFilterFlags & SimVehicleObjectType)
          && !static_cast<Vehicle *>(list[i])->statusFlags.test(SS_VEHICLE_STATUS_RADAR_VISIBLE))
         continue;
      if (list[i]->getType() & SS_MAP_CONTACT_OBJECT_TYPES) {
         if (!sMapCheatEnabled && (icon.teamMask != viewerTeam || (!gCampaignRoster.saveGameLoaded && !gServerSettings.teamsEnabled)))
            continue;
         collectSensorContactForMap(&icon, list[i], viewerTeam);
      }
      else {
         if (list[i]->getType() & SSStaticShapeObjectType) {
            StaticShape *shape = dynamic_cast<StaticShape *>(list[i]);
            if (!shape || !shape->m_v5FlagA || !shape->m_v5FlagB)
               continue;
         }
         if (list[i]->getType() & SSNavMarkerObjectType) {
            ESNavMarker *marker = dynamic_cast<ESNavMarker *>(list[i]);
            if (!marker || !marker->displayable || !(marker->teamMask & viewerTeam) ||
                marker->markerIsOthersPersonal( viewerTeam, manager))
               continue;
            icon.teamMask = teamMaskFromColourCode(marker->colorIndex);
            name = marker->nameString;
            if (name)
               icon.displayTag = stringTable.insert(name, false);
         }
      }
      m_icons.push_back(icon);
   }

   if (!gCampaignRoster.saveGameLoaded)
      findNearestContainerForTask(controlObject);
   for (Int32 j = 0; j < m_icons.size(); ++j)
      selectContactArtByKind(&m_icons[j]);
   m_qsort(m_icons.address(), m_icons.size(), sizeof(Icon), compareMapIconDrawOrder);
   if (hadSelection)
      cacheMapRecordByOwner(selected);
   collectActiveMapRecordPointers(m_iconPointers);
   copyMapIconPositionsFromSource(previousIcons);
   placeAllMapIconLabels();
   iterateIconPlacementUntilStable();
}


// Relaxes the label anchors until a pass leaves the worst overlap fraction
// exactly where the previous one did (a float compare for equality, as in the original), at most five passes.  The first pass is compared
// with 1.1f, which no overlap fraction (clamped to 1.0) can equal.  Skipped altogether when there are no icon pointers.
//@WRITTEN 0x00511b1c SimGui::HudMapView::iterateIconPlacementUntilStable
void HudMapView::iterateIconPlacementUntilStable()
{
   if (m_iconPointers.size() == 0)
      return;
   float previous = 1.1f;
   for (Int32 pass = 0; pass < 5; ++pass) {
      float worst = relaxAllIconAnchorsOnce();
      if (worst == previous)
         break;
      previous = worst;
   }
}

//@WRITTEN 0x00511b60 SimGui::HudMapView::relaxAllIconAnchorsOnce
float HudMapView::relaxAllIconAnchorsOnce()
{
   float worst = 0.0f;
   for (Int32 i = 0; i < m_iconPointers.size(); ++i) {
      float overlap = chooseMapIconAnchorAvoidingOverlap(m_iconPointers[i]);
      if (overlap > worst)
         worst = overlap;
   }
   return worst;
}

// Original data: holds the eight anchor codes in order, the three-entry scratch
// list (the current anchor and its two neighbours) that chooseMapIconAnchorAvoidingOverlap rewrites.
static Int32 sMapIconAnchorOrder[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
static Int32 sMapIconAnchorNeighbours[3] = { 0, 1, 2 };

//@WRITTEN 0x00511bac SimGui::HudMapView::chooseMapIconAnchorAvoidingOverlap
float HudMapView::chooseMapIconAnchorAvoidingOverlap(Icon *icon)
{
   if (!rectFitsWithinMapExtent(icon->labelPosition, icon->labelExtent) || icon->mapBoundsFlags != 0)
      icon->requestedLabelAnchor = 9;

   Int32 *candidates;
   Int32 candidateCount;
   if (icon->requestedLabelAnchor != 9) {
      sMapIconAnchorNeighbours[0] = icon->requestedLabelAnchor;
      sMapIconAnchorNeighbours[1] = icon->requestedLabelAnchor - 1;
      sMapIconAnchorNeighbours[2] = icon->requestedLabelAnchor + 1;
      if (sMapIconAnchorNeighbours[1] < 0)
         sMapIconAnchorNeighbours[1] = 7;
      if (sMapIconAnchorNeighbours[2] > 7)
         sMapIconAnchorNeighbours[2] = 0;
      candidates = sMapIconAnchorNeighbours;
      candidateCount = 3;
   } else {
      candidates = sMapIconAnchorOrder;
      candidateCount = 8;
   }

   float best = 1.0f;
   icon->selectedLabelAnchor = candidates[0];
   for (Int32 i = 0; i < candidateCount; ++i) {
      Point2I candidate = computeMapIconAnchor(icon, candidates[i]);
      if (!rectFitsWithinMapExtent(candidate, icon->labelExtent))
         continue;
      RectI rect;
      rect.upperL = candidate;
      rect.lowerR = candidate;
      rect.lowerR += icon->labelExtent;
      float overlap = computeMaxIconOverlapFraction(&rect, icon);
      if (best > overlap) {
         best = overlap;
         icon->selectedLabelAnchor = candidates[i];
      }
   }
   icon->labelPosition = computeMapIconAnchor(icon, icon->selectedLabelAnchor);
   if (best > 1.0f)
      best = 1.0f;
   return best;
}

//@WRITTEN 0x00511d6c SimGui::HudMapView::computeMaxIconOverlapFraction
float HudMapView::computeMaxIconOverlapFraction(RectI *rect, Icon *self)
{
   float worst = 0.0f;
   for (Int32 i = 0; i < m_iconPointers.size(); ++i) {
      if (m_iconPointers[i] == self)
         continue;
      RectI other;
      other.upperL = m_iconPointers[i]->labelPosition;
      other.lowerR = m_iconPointers[i]->labelPosition;
      other.lowerR += m_iconPointers[i]->labelExtent;
      RectI clipped = *rect;
      if (rectClip(&clipped, &other)) {
         float fraction = (float)(clipped.len_x() * clipped.len_y()) / (float)(rect->len_x() * rect->len_y());
         if (fraction > worst)
            worst = fraction;
      }
   }
   if (worst > 1.0f)
      worst = 1.0f;
   return worst;
}

//@WRITTEN 0x00511e94 SimGui::HudMapView::rectFitsWithinMapExtent
bool HudMapView::rectFitsWithinMapExtent(Point2I rectPosition, Point2I rectExtent)
{
   if (rectPosition.x < 0 || rectPosition.y < 0)
      return false;
   if (rectPosition.x + rectExtent.x > extent.x || rectPosition.y + rectExtent.y > extent.y)
      return false;
   return true;
}

//@WRITTEN 0x00511ed4 SimGui::HudMapView::copyMapIconPositionsFromSource
void HudMapView::copyMapIconPositionsFromSource(Vector<Icon> &source)
{
   for (Int32 i = 0; i < m_iconPointers.size(); ++i) {
      for (Int32 j = 0; j < source.size(); ++j) {
         if (source[j].ownerObjectId == m_iconPointers[i]->ownerObjectId) {
            m_iconPointers[i]->requestedLabelAnchor = source[j].selectedLabelAnchor;
            m_iconPointers[i]->selectedLabelAnchor = source[j].selectedLabelAnchor;
            source.erase(j);
         }
      }
   }
}

//@WRITTEN 0x00511f94 SimGui::HudMapView::placeAllMapIconLabels
void HudMapView::placeAllMapIconLabels()
{
   for (Int32 i = 0; i < m_iconPointers.size(); ++i) {
      measureMapIconLabel(m_iconPointers[i]);
      m_iconPointers[i]->labelPosition = computeMapIconAnchor(m_iconPointers[i], m_iconPointers[i]->selectedLabelAnchor);
   }
}

//@WRITTEN 0x00511ff4 SimGui::HudMapView::computeMapIconAnchor
Point2I HudMapView::computeMapIconAnchor(Icon *icon, Int32 anchor)
{
   Point2I pos = icon->screenPosition;
   GFXBitmap *bitmap = icon->iconBitmap;
   Int32 halfWidth = bitmap->width;
   Int32 halfHeight = bitmap->height;
   Point2I labelSize = icon->labelExtent;
   pos.y -= 2;
   halfHeight >>= 1;
   halfWidth >>= 1;
   switch (anchor) {
      case AnchorRight: pos += Point2I(halfWidth + 3, -(labelSize.y >> 1)); break;
      case AnchorLeft: pos += Point2I(-halfWidth - 3 - labelSize.x, -(labelSize.y >> 1)); break;
      case AnchorUpperRight: pos += Point2I(halfWidth + 3, -halfHeight - labelSize.y); break;
      case AnchorLowerRight: pos += Point2I(halfWidth + 3, halfHeight); break;
      case AnchorUpperLeft: pos += Point2I(-halfWidth - 3 - labelSize.x, -halfHeight - labelSize.y); break;
      case AnchorLowerLeft: pos += Point2I(-halfWidth - 3 - labelSize.x, halfHeight); break;
      case AnchorAbove: pos += Point2I(-(labelSize.x >> 1), -halfHeight - 3 - labelSize.y); break;
      case AnchorBelow: pos += Point2I(-(labelSize.x >> 1), halfHeight + 3); break;
   }
   return pos;
}

//@WRITTEN 0x00512184 SimGui::HudMapView::measureMapIconLabel
void HudMapView::measureMapIconLabel(Icon *icon)
{
   GFXFont *font = (hudCanvasMeetsMinResolution(manager) == 1) ? m_mapFontHigh : m_mapFontLow;
   icon->labelExtent(font->getStrWidth(icon->displayTag), font->getHeight());
}

//@WRITTEN 0x005121d8 SimGui::HudMapView::collectActiveMapRecords
void HudMapView::collectActiveMapRecords(Vector<Icon> &out)
{
   out.clear();
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_icons[i].displayTag)
         out.push_back(m_icons[i]);
   }
}

//@WRITTEN 0x0051224c SimGui::HudMapView::collectActiveMapRecordPointers
void HudMapView::collectActiveMapRecordPointers(Vector<Icon *> &out)
{
   out.clear();
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_icons[i].displayTag)
         out.push_back(&m_icons[i]);
   }
}

//@WRITTEN 0x005122ac SimGui::HudMapView::onPreRender
void HudMapView::onPreRender()
{

   if (m_zoomAnimating && getManager()->getCurrentTime() - m_lastZoomUpdateTime > SS_HUD_MAP_ZOOM_STEP_INTERVAL) {
      m_lastZoomUpdateTime = getManager()->getCurrentTime();
      m_mapScale += m_mapScaleStep;
      bool reachedTarget = false;
      if (m_mapScaleStep > 0.0f && m_mapScale >= m_targetMapScale)
         reachedTarget = true;
      if (m_mapScaleStep < 0.0f && m_mapScale <= m_targetMapScale)
         reachedTarget = true;
      if (reachedTarget) {
         m_mapScale = m_targetMapScale;
         m_zoomAnimating = false;
      }
      Point2I previousExtent = extent;       // original copies the old extent to a stack slot and never reads it
      extent.set(static_cast<Int32>(SS_HUD_MAP_BASE_EXTENT * m_mapScale), static_cast<Int32>(SS_HUD_MAP_BASE_EXTENT * m_mapScale));
      recomputeMapItemScreenPositions();
      centerMapViewOnObject();
      applyMapViewPosition();
      m_positionNeedsUpdate = false;
   }
   // The previous position the pre-render saw; its first-use guard is.
   static Point2I lastPosition;
   if (m_positionNeedsUpdate || lastPosition != position)
      applyMapViewPosition();
   lastPosition = position;
   m_positionNeedsUpdate = false;
   if (sMapBuilt || getManager()->getCurrentTime() - m_lastObjectListUpdateTime > SS_HUD_MAP_OBJECT_LIST_INTERVAL) {
      m_lastObjectListUpdateTime = getManager()->getCurrentTime();
      buildMapObjectList();
      updateHoverSelection(true, globalToLocalCoord(root->getCursorPos()));
      setUpdate();
      sMapBuilt = false;
   }
   setUpdate();
}

//@WRITTEN 0x004cd270 SimGui::HudMapView::~HudMapView
// The destructor is the compiler's own; an explicit ~HudMapView() adds vtable-pointer stores the original one lacks.
// Its original body (775 B) expands ~Resource and Resource::unlock(int) inline for all 15 members.  bcc32 does that only in a
// translation unit that has already expanded those destructors inline; this unit has not, so its copy is the 379 B out-of-line
// form.  The original copy comes from the tag-registration unit,
// where 'HUmv' is registered (simGuiPersTags.cpp), and that unit's copy is the one the linker keeps (it sorts first).

//@WRITTEN 0x005124d4 SimGui::HudMapView::onRender
void HudMapView::onRender(GFXSurface *sfc, Point2I offset, const Box2I &)
{
   // The sixteen terrain tiles, four by four, each 256 map units scaled by the zoom; the stretch is one pixel over so the tiles overlap.
   Point2I tileAt = offset;
   Point2I tileExtent(static_cast<Int32>(SS_HUD_MAP_TILE_SIZE * m_mapScale), static_cast<Int32>(SS_HUD_MAP_TILE_SIZE * m_mapScale));
   for (Int32 row = 0; row < 4; ++row) {
      tileAt.x = offset.x;
      for (Int32 column = 0; column < 4; ++column) {
         GFXBitmap *tile = sMapBitmaps[row][column];
         Point2I stretch(tileExtent.x + 1, tileExtent.y + 1);
         sfc->drawBitmap2d(tile, &tileAt, &stretch, GFX_FLIP_NONE);
         tileAt.x += tileExtent.x;
      }
      tileAt.y += tileExtent.y;
   }
   renderMapWorldOverlay(sfc, offset);
   drawSensorRangeRings(sfc, offset);
   drawCommandOrderMarkers(sfc, offset);
   drawTaskListEntries(sfc, offset);
   selectLayoutForResolution(sfc, offset);
}

// ---- the map's world overlay and sensor-range rings --------------------------------------------------------------------------------------
// The world palette's colour slot the grid lines are drawn in (its palette key, SS_HUD_MAP_TERRAIN_PALETTE_KEY, is defined with the map state above).
#define SS_HUD_MAP_GRID_COLOR_SLOT 0xeb

// Grid lines are drawn every 500 world units.
#define SS_HUD_MAP_GRID_SPACING 500.0f

// 1,340 B, `ret 8`.  The map's grid: the client world's palette (SimGame world 2) is searched for the multipalette keyed
// SS_HUD_MAP_TERRAIN_PALETTE_KEY (the inlined GFXPalette::findMultiPalette ladder, falling back to the first one), its identity map gives the line colour
// (slot 0xeb), and a line is drawn every 500 world units (62.5 map units) in each direction, the border split evenly between both sides.
//@WRITTEN 0x00512614 SimGui::HudMapView::renderMapWorldOverlay
void HudMapView::renderMapWorldOverlay(GFXSurface *sfc, Point2I offset)
{
   Int32 i;
   GFXPalette::MultiPalette *gridPalette;
   gridPalette = SimGame::get()->getWorld(SimGame::CLIENT)->getPalette()->findMultiPalette(SS_HUD_MAP_TERRAIN_PALETTE_KEY);
   UInt32 gridColor = gridPalette->identityMap[SS_HUD_MAP_GRID_COLOR_SLOT];
   float gridWorldSpacing = SS_HUD_MAP_GRID_SPACING;
   float spacing = mapUnitsFromSensorRange(gridWorldSpacing);
   Int32 lineCount = static_cast<Int32>(SS_HUD_MAP_BASE_EXTENT / spacing);
   Int32 firstLine = SS_HUD_MAP_INITIAL_EXTENT - static_cast<Int32>(lineCount * spacing);
   firstLine /= 2;
   lineCount++;
   Point2F a, b;
   Point2I from, to;
   for (i = 0; i < lineCount; i++) {
      a.x = i * spacing + firstLine;
      a.y = 0.0f;
      b.x = a.x;
      b.y = SS_HUD_MAP_BASE_EXTENT;
      from = screenCellFromMapPoint(a);
      to = screenCellFromMapPoint(b);
      from += offset;
      to += offset;
      sfc->drawLine2d(&from, &to, gridColor);
   }
   for (i = 0; i < lineCount; i++) {
      a.x = 0.0f;
      a.y = i * spacing + firstLine;
      b.x = SS_HUD_MAP_BASE_EXTENT;
      b.y = a.y;
      from = screenCellFromMapPoint(a);
      to = screenCellFromMapPoint(b);
      from += offset;
      to += offset;
      sfc->drawLine2d(&from, &to, gridColor);
   }
}

// The ring palette key and its two fill slots (the unclassified icon byte picks 0xfc when set, 0xfd when clear).
#define SS_HUD_MAP_RING_PALETTE_KEY 0x7b5

#define SS_HUD_MAP_RING_SLOT_SET 0xfc

#define SS_HUD_MAP_RING_SLOT_CLEAR 0xfd

// Sensor rings are 31 points of a unit circle at 0.20268 radians (a hair over 2 pi / 31 steps); a component under 0.1 is snapped to zero.
#define SS_HUD_MAP_RING_POINTS 31

#define SS_HUD_MAP_RING_ANGLE_STEP 0.20268f

#define SS_HUD_MAP_RING_SNAP 0.1

// The icon category whose ring is drawn only as an outline, and only while the map cheat is on.
#define SS_HUD_MAP_OUTLINE_RING_CATEGORY 5

// Original unit circle and its built latch, filled on the first ring draw.
static float   sMapRingUnit[ SS_HUD_MAP_RING_POINTS ][ 2 ];

static bool    sMapRingBuilt = false;

// 1,450 B, `ret 8`. it draws, for every
// icon with a sensor range, a ring of that range (scaled by the zoom) around the icon: a translucent filled polygon through a PointArray (fill slot by the
// icon's flag byte) or, for category-5 icons while the map cheat is on, a team-coloured outline.  The 31-point unit circle is built on the first call.
//@WRITTEN 0x00512b58 SimGui::HudMapView::drawSensorRangeRings
void HudMapView::drawSensorRangeRings(GFXSurface *sfc, Point2I offset)
{
   Int32 i;
   if (!sMapRingBuilt) {
      float angle = 0.0f;
      for (Int32 k = 0; k < SS_HUD_MAP_RING_POINTS; k++) {
         sMapRingUnit[k][ 0 ] = cos(angle);
         sMapRingUnit[k][ 1 ] = sin(angle);
         angle = SS_HUD_MAP_RING_ANGLE_STEP + angle;
         if (fabs(sMapRingUnit[k][ 0 ]) < SS_HUD_MAP_RING_SNAP)
            sMapRingUnit[k][ 0 ] = 0.0f;
         if (fabs(sMapRingUnit[k][ 1 ]) < SS_HUD_MAP_RING_SNAP)
            sMapRingUnit[k][ 1 ] = 0.0f;
      }
      sMapRingBuilt = true;
   }

   sfc->setFillMode(GFX_FILL_CONSTANT);
   sfc->setShadeSource(GFX_SHADE_NONE);
   sfc->setHazeSource(GFX_HAZE_NONE);
   sfc->setTransparency(false);
   RectI *clip = sfc->getClipRect();
   RectF viewport(static_cast<float>(clip->upperL.x), static_cast<float>(clip->upperL.y),
                  static_cast<float>(clip->lowerR.x + 1), static_cast<float>(clip->lowerR.y + 1));
   TS::PointArray points(sfc, viewport);
   points.reset();
   points.useIntensities(false);
   points.useTextures(false);
   points.useBackFaceTest(false);
   points.useHazes(false);
   TS::VertexIndexPair ring[SS_HUD_MAP_RING_POINTS];
   for (i = 0; i < m_icons.size(); i++) {
      if (m_icons[i].sensorRange > 0.0f) {
         float radius = m_icons[i].sensorRange * m_mapScale;
         if (m_icons[i].recordCategory != SS_HUD_MAP_OUTLINE_RING_CATEGORY) {
            sfc->setAlphaSource(GFX_ALPHA_FILL);
            sfc->setFillColor(m_icons[i].unclassifiedIconByte ? SS_HUD_MAP_RING_SLOT_SET : SS_HUD_MAP_RING_SLOT_CLEAR, SS_HUD_MAP_RING_PALETTE_KEY);
            for (Int32 j = 0; j < SS_HUD_MAP_RING_POINTS; j++) {
               Point3F p(sMapRingUnit[j][ 0 ], sMapRingUnit[j][ 1 ], 0.0f);
               p *= radius;
               p += Point3F(m_icons[i].mapPosition.x * m_mapScale + offset.x, m_icons[i].mapPosition.y * m_mapScale + offset.y, 1.0f);
               ring[j].fVertexIndex = points.addProjectedPoint(p);
            }
            points.drawProjectedPoly(SS_HUD_MAP_RING_POINTS, ring, 0);
            continue;
         }
         if (sMapCheatEnabled) {
            sfc->setAlphaSource(GFX_ALPHA_NONE);
            UInt32 teamColor = teamColourCodeFromMask(m_icons[i].teamMask);
            Point2I previous;
            Point2I current;
            Point2F p;
            p.set(sMapRingUnit[SS_HUD_MAP_RING_POINTS - 1][ 0 ], sMapRingUnit[SS_HUD_MAP_RING_POINTS - 1][ 1 ]);
            p *= radius;
            p += Point2F(m_icons[i].mapPosition.x * m_mapScale + offset.x, m_icons[i].mapPosition.y * m_mapScale + offset.y);
            previous.set(static_cast<Int32>(p.x), static_cast<Int32>(p.y));
            for (Int32 j = 0; j < SS_HUD_MAP_RING_POINTS; j++) {
               p.set(sMapRingUnit[j][ 0 ], sMapRingUnit[j][ 1 ]);
               p *= radius;
               p += Point2F(m_icons[i].mapPosition.x * m_mapScale + offset.x, m_icons[i].mapPosition.y * m_mapScale + offset.y);
               current.set(static_cast<Int32>(p.x), static_cast<Int32>(p.y));
               sfc->drawLine2d(&previous, &current, teamColor);
               previous = current;
            }
         }
      }
   }
   sfc->setFillMode(GFX_FILL_CONSTANT);
   sfc->setShadeSource(GFX_SHADE_NONE);
   sfc->setHazeSource(GFX_HAZE_NONE);
   sfc->setAlphaSource(GFX_ALPHA_NONE);
}

//@WRITTEN 0x0051310c SimGui::HudMapView::drawTaskListEntries
void HudMapView::drawTaskListEntries(GFXSurface *sfc, Point2I offset)
{
   PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>(manager->findObject(PlayerPSCId));
   ESNavMarker *marker = psc->ssGetControlObject()->refreshOrderTargetEntry();
   if (marker) {
      for (Int32 i = 0; i < m_icons.size(); ++i) {
         if (m_icons[i].recordCategory == 0) {
            Point3F markerPosition = marker->getTransform().p;
            Point2F mapPoint = mapPointFromWorld(Point2F(markerPosition.x, markerPosition.y), Point2F(gServerSettings.worldBoundsX, gServerSettings.worldBoundsY));
            Point2I markerScreen = screenCellFromMapPoint(mapPoint);
            Point2I from = m_icons[i].screenPosition;
            from += offset;
            Point2I to = markerScreen;
            to += offset;
            sfc->drawLine2d(&from, &to, 0xff);
            return;
         }
      }
   }
}


#define SS_MAP_ORDER_KIND_ATTACK 2

#define SS_MAP_ORDER_KIND_TARGET_OR_POINT 4

#define SS_MAP_ORDER_KIND_TARGET 8

// The line colours: attack, a point or non-structure target, and a structure (StaticShape) or reacting-point target.
#define SS_MAP_ORDER_LINE_ATTACK 0xf2

#define SS_MAP_ORDER_LINE_TARGET 0xf1

#define SS_MAP_ORDER_LINE_STRUCTURE 0xff

//@WRITTEN 0x005132d0 SimGui::HudMapView::drawCommandOrderMarkers
void HudMapView::drawCommandOrderMarkers(GFXSurface *sfc, Point2I offset)
{
   if (!gCampaignRoster.saveGameLoaded)
      return;
   SimManager *campaignManager = SimGame::get()->getManager(SimGame::SERVER);
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_icons[i].recordCategory == 5)
         continue;
      if (m_icons[i].recordCategory == 0)
         continue;
      Vehicle *squadVehicle = static_cast<Vehicle *>(campaignManager->findObject(m_icons[i].ownerObjectId));
      if (squadVehicle->orderList.size() == 0)
         continue;
      Vehicle::Order *order = squadVehicle->orderList.last();
      bool haveTarget = false;
      UInt8 lineColor;
      Point3F targetPosition;
      switch (order->kind) {
         case SS_MAP_ORDER_KIND_ATTACK: {
            haveTarget = true;
            lineColor = SS_MAP_ORDER_LINE_ATTACK;
            Vehicle::OrderAttack *attack = static_cast<Vehicle::OrderAttack *>(order);
            SimMovement *target = static_cast<SimMovement *>(campaignManager->findObject(attack->targetId));
            targetPosition = target->getTransform().p;
            break;
         }
         case SS_MAP_ORDER_KIND_TARGET_OR_POINT: {
            Vehicle::OrderGuard *move = static_cast<Vehicle::OrderGuard *>(order);
            if (move->targetId != 0) {
               haveTarget = true;
               SimMovement *target = static_cast<SimMovement *>(campaignManager->findObject(move->targetId));
               targetPosition = target->getTransform().p;
               if (dynamic_cast<StaticShape *>(target))
                  lineColor = SS_MAP_ORDER_LINE_STRUCTURE;
               else
                  lineColor = SS_MAP_ORDER_LINE_TARGET;
            }
            else if (squadVehicle->taskController->stamps.taskType != SSAiTaskOwner::AiTaskNone) {
               haveTarget = true;
               targetPosition = move->point;
               lineColor = SS_MAP_ORDER_LINE_STRUCTURE;
            }
            break;
         }
         case SS_MAP_ORDER_KIND_TARGET: {
            haveTarget = true;
            lineColor = SS_MAP_ORDER_LINE_TARGET;
            Vehicle::OrderFormation *attack = static_cast<Vehicle::OrderFormation *>(order);
            SimMovement *target = static_cast<SimMovement *>(campaignManager->findObject(attack->targetId));
            targetPosition = target->getTransform().p;
            break;
         }
      }
      if (!haveTarget)
         continue;
      Point2F mapPoint = mapPointFromWorld(Point2F(targetPosition.x, targetPosition.y), Point2F(gServerSettings.worldBoundsX, gServerSettings.worldBoundsY));
      Point2I targetScreen = screenCellFromMapPoint(mapPoint);
      Point2I from = m_icons[i].screenPosition;
      from += offset;
      Point2I to = targetScreen;
      to += offset;
      sfc->drawLine2d(&from, &to, lineColor);
   }
}

//@WRITTEN 0x005135cc SimGui::HudMapView::selectLayoutForResolution
void HudMapView::selectLayoutForResolution(GFXSurface *sfc, Point2I offset)
{
   GFXFont *font = *((hudCanvasMeetsMinResolution(manager) == SS_HUD_HIGH_RESOLUTION) ? &m_mapFontHigh : &m_mapFontLow);
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_hoveredMapIcon == 0 || m_hoveredMapIcon != &m_icons[i])
         drawContactMarkerForTeam(sfc, &m_icons[i], offset, font);
   }
   if (m_hoveredMapIcon)
      drawContactMarkerForTeam(sfc, m_hoveredMapIcon, offset, font);
}

//@WRITTEN 0x00513694 SimGui::HudMapView::drawContactMarkerForTeam
void HudMapView::drawContactMarkerForTeam(GFXSurface *sfc, Icon *icon, Point2I offset, GFXFont *font)
{
   UInt32 teamColor = teamColourCodeFromMask(icon->teamMask);
   bool highlighted = (icon == m_selectedMapIcon || icon == m_hoveredMapIcon);
   GFXBitmap *bitmap = highlighted ? icon->alternateIconBitmap : icon->iconBitmap;
   Point2I center = icon->screenPosition;
   RectI markerRect;
   if (bitmap) {
      Point2I at(center.x - (bitmap->width >> 1), center.y - (bitmap->height >> 1));
      at += offset;
      markerRect.upperL = at;
      markerRect.lowerR = at;
      markerRect.lowerR.x += bitmap->width;
      markerRect.lowerR.y += bitmap->height;
      sfc->drawBitmap2d(bitmap, &at, (GFXFlipFlag) icon->hitTestMode);
   }
   else {
      RectI square;
      square.upperL.set(center.x - 2, center.y - 2);
      square.lowerR.x = center.x + 2;
      square.lowerR.y = center.y + 2;
      square.upperL += offset;
      square.lowerR += offset;
      sfc->drawRect2d_f(&square, 0xf9);
      markerRect = square;
   }
   if (icon->displayTag) {
      Point2I labelAt = icon->labelPosition;
      labelAt += offset;
      if (icon == m_hoveredMapIcon) {
         switch (icon->selectedLabelAnchor) {
            case AnchorRight: case AnchorUpperLeft: case AnchorUpperRight: labelAt.x += 2; break;
            case AnchorAbove: labelAt.y -= 1; break;
            case AnchorBelow: labelAt.y += 1; break;
            default: labelAt.x -= 2; break;
         }
         RectI frame(labelAt.x - 2, labelAt.y + 1, labelAt.x + icon->labelExtent.x + 2, labelAt.y + icon->labelExtent.y + 2);
         sfc->drawRect2d_f(&frame, 0xf7);
         sfc->drawRect2d(&frame, teamColor);
      }
      sfc->drawText_p(font, &labelAt, icon->displayTag);
   }
}


// The click's cell in world coordinates: the cell in map units, then the map-to-world conversion about the world origin (inlined by onMouseDown).
inline Point2F HudMapView::worldPointFromLocalCell(Point2I cell)
{
   Point2F mapPoint = mapPointFromLocalCell(cell);
   return worldPointFromMap(mapPoint, Point2F(getWorldBounds()));
}

//@WRITTEN 0x00513894 SimGui::HudMapView::onAdd
bool HudMapView::onAdd()
{
   Int32 i;
   if (!Control::onAdd())
      return false;
   extent.set(SS_HUD_MAP_INITIAL_EXTENT, SS_HUD_MAP_INITIAL_EXTENT);
   position.set(0, 0);

   // Thirteen icon arrays: each load is blocking, replaces (and unlocks) the previous resource, and makes every bitmap in the array transparent.
   m_iconNav = SimResource::loadByName(manager, "mapIconNav.pba", true);
   for (i = 0; i < m_iconNav->getCount(); ++i)
      m_iconNav->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconHerc = SimResource::loadByName(manager, "mapIconHerc.pba", true);
   for (i = 0; i < m_iconHerc->getCount(); ++i)
      m_iconHerc->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconTank = SimResource::loadByName(manager, "mapIconTank.pba", true);
   for (i = 0; i < m_iconTank->getCount(); ++i)
      m_iconTank->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconFlyer = SimResource::loadByName(manager, "mapIconFlyer.pba", true);
   for (i = 0; i < m_iconFlyer->getCount(); ++i)
      m_iconFlyer->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconTurret = SimResource::loadByName(manager, "mapIconTurret.pba", true);
   for (i = 0; i < m_iconTurret->getCount(); ++i)
      m_iconTurret->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconDrone = SimResource::loadByName(manager, "mapIconDrone.pba", true);
   for (i = 0; i < m_iconDrone->getCount(); ++i)
      m_iconDrone->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconNavHigh = SimResource::loadByName(manager, "mapIconNav_h.pba", true);
   for (i = 0; i < m_iconNavHigh->getCount(); ++i)
      m_iconNavHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconHercHigh = SimResource::loadByName(manager, "mapIconHerc_h.pba", true);
   for (i = 0; i < m_iconHercHigh->getCount(); ++i)
      m_iconHercHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconTankHigh = SimResource::loadByName(manager, "mapIconTank_h.pba", true);
   for (i = 0; i < m_iconTankHigh->getCount(); ++i)
      m_iconTankHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconFlyerHigh = SimResource::loadByName(manager, "mapIconFlyer_h.pba", true);
   for (i = 0; i < m_iconFlyerHigh->getCount(); ++i)
      m_iconFlyerHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconTurretHigh = SimResource::loadByName(manager, "mapIconTurret_h.pba", true);
   for (i = 0; i < m_iconTurretHigh->getCount(); ++i)
      m_iconTurretHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconDroneHigh = SimResource::loadByName(manager, "mapIconDrone_h.pba", true);
   for (i = 0; i < m_iconDroneHigh->getCount(); ++i)
      m_iconDroneHigh->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_iconOutOfRange = SimResource::loadByName(manager, "mapIconOor.pba", true);
   for (i = 0; i < m_iconOutOfRange->getCount(); ++i)
      m_iconOutOfRange->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   m_mapFontHigh = SimResource::loadByName(manager, "hud_high.pft", true);
   m_mapFontLow = SimResource::loadByName(manager, "hud_low.pft", true);

   m_lastObjectListUpdateTime = getManager()->getCurrentTime();
   buildMapObjectList();
   setUpdate();
   return true;
}

//@WRITTEN 0x0051424c SimGui::HudMapView::onWake
void HudMapView::onWake()
{
   if (Console->getBoolVariable("$Gui::MapViewPrefSet", false)) {
      m_zoomLevel = Console->getIntVariable("$Gui::MapViewZoom", 0);
      if (m_zoomLevel >= SS_HUD_MAP_ZOOM_LEVEL_COUNT)
         m_zoomLevel = SS_HUD_MAP_MAX_ZOOM_LEVEL;
      if (m_zoomLevel < 0)
         m_zoomLevel = 0;
      m_mapScale = kHudMapScaleByLevel[m_zoomLevel];
      extent.set(static_cast<Int32>(SS_HUD_MAP_BASE_EXTENT * m_mapScale), static_cast<Int32>(SS_HUD_MAP_BASE_EXTENT * m_mapScale));
      recomputeMapItemScreenPositions();
      position.x = Console->getIntVariable("$Gui::MapViewPosX", 0);
      position.y = Console->getIntVariable("$Gui::MapViewPosY", 0);
   }
   else
      centerMapViewOnDefaultIcon();
   applyMapViewPosition();
}

//@WRITTEN 0x00514334 SimGui::HudMapView::onRemove
void HudMapView::onRemove()
{
   Console->setBoolVariable("$Gui::MapViewPrefSet", true);
   Console->setIntVariable("$Gui::MapViewZoom", m_zoomLevel);
   Console->setIntVariable("$Gui::MapViewPosX", position.x);
   Console->setIntVariable("$Gui::MapViewPosY", position.y);
   Control::onRemove();
}

//@WRITTEN 0x00514390 SimGui::HudMapView::centerMapViewOnDefaultIcon
void HudMapView::centerMapViewOnDefaultIcon()
{
   m_mapCenter.set(SS_HUD_MAP_DEFAULT_CENTER_COORD, SS_HUD_MAP_DEFAULT_CENTER_COORD);

   for (Int32 index = 0; index < m_icons.size(); ++index) {
      if (m_icons[index].recordCategory == SS_HUD_MAP_DEFAULT_CENTER_CATEGORY) {
         m_mapCenter = m_icons[index].mapPosition;
         break;
      }
   }

   centerMapViewOnObject();
   m_positionNeedsUpdate = true;
}

//@WRITTEN 0x005143f8 SimGui::HudMapView::getMouseCursorTag
Int32 HudMapView::getMouseCursorTag()
{
   if (m_draggingMap)
      return IDCUR_GRAB;
   switch (getCurrentOrderType()) {
      case OrderCommand:
         return IDCUR_HAND;
      case OrderDropNavMarker:
         switch (m_selectedMapIcon->teamMask) {
            case TeamMaskYellow: return IDCUR_NAV_YELLOW;
            case TeamMaskBlue: return IDCUR_NAV_BLUE;
            case TeamMaskRed: return IDCUR_NAV_RED;
            case TeamMaskPurple: return IDCUR_NAV_PURPLE;
            default: return IDCUR_NAV_PURPLE;
         }
      case OrderGoto: return IDCUR_GOTO;
      case OrderAttack: return IDCUR_ATTACK;
      case OrderDefend: return IDCUR_DEFEND;
      case OrderJoinFormation: return IDCUR_JOIN;
   }
   return IDCUR_HAND;
}


//@WRITTEN 0x005144a8 SimGui::HudMapView::mapExtentExceedsView
bool HudMapView::mapExtentExceedsView()
{
   if (parent->extent.x < extent.x)
      return true;
   if (parent->extent.y < extent.y)
      return true;
   return false;
}

//@WRITTEN 0x005144d4 SimGui::HudMapView::onMouseDown
void HudMapView::onMouseDown(const Event &event)
{
   m_draggingMap = false;
   if (m_zoomAnimating) {
      Responder::onMouseDown(event);
      return;
   }
   Point2I local = globalToLocalCoord(event.ptMouse);
   updateHoverSelection(false, local);
   if (m_selectedMapIcon) {
      // A squad member is selected: the click is its order target, the cell under the cursor converted back to world coordinates.
      issueOrder(worldPointFromLocalCell(local));
   }
   else if (m_hoveredMapIcon) {
      if (m_hoveredMapIcon->recordCategory != SS_HUD_MAP_NOT_SELECTABLE_CATEGORY) {
         m_selectedMapIcon = m_hoveredMapIcon;
         setUpdate();
      }
      else
         Sfx::Manager::Play(manager, IDSFX_NO_TARGET);
   }
}

//@WRITTEN 0x00514660 SimGui::HudMapView::cacheMapRecordByOwner
void HudMapView::cacheMapRecordByOwner(Icon icon)
{
   m_selectedMapIcon = 0;
   for (Int32 i = 0; i < m_icons.size(); ++i) {
      if (m_icons[i].ownerObjectId == icon.ownerObjectId) {
         m_selectedMapIcon = &m_icons[i];
         break;
      }
   }
}

//@WRITTEN 0x005146a8 SimGui::HudMapView::getCurrentOrderType
Int32 HudMapView::getCurrentOrderType()
{
   if (m_selectedMapIcon == 0 && m_hoveredMapIcon != 0) {
      if (m_hoveredMapIcon->recordCategory != 5)
         return OrderCommand;
      else
         return OrderCannotSelect;
   }
   if (m_selectedMapIcon == 0)
      return OrderNone;
   if (m_selectedMapIcon->recordCategory == 0)
      return OrderDropNavMarker;
   if (m_hoveredMapIcon == 0 || (m_hoveredMapIcon->mapFilterFlags & SSNavMarkerObjectType))
      return OrderGoto;
   if (teamsHostile((UInt8)m_selectedMapIcon->teamMask, (UInt8)m_hoveredMapIcon->teamMask))
      return OrderAttack;
   if (m_hoveredMapIcon->recordCategory == 0)
      return OrderJoinFormation;
   return OrderDefend;
}


//@WRITTEN 0x00514778 SimGui::HudMapView::issueOrder
void HudMapView::issueOrder(Point2F target)
{
   if (m_selectedMapIcon == 0) {
      Sfx::Manager::Play(manager, IDSFX_NO_TARGET);
      return;
   }
   Console->evaluatef("$Order::Recipient = \"PlayerSquad\\\\squadmate%d\";", m_selectedMapIcon->recordCategory);
   switch (getCurrentOrderType()) {
      case OrderDropNavMarker:
         Console->evaluatef("playerDropNavMarker(%f, %f);", target.x, target.y);
         m_selectedMapIcon = 0;
         break;
      case OrderGoto:
         Console->evaluatef("orderSquadMate($Order::Recipient, \"guard\", %f, %f, 0);", target.x, target.y);
         m_selectedMapIcon = 0;
         break;
      case OrderJoinFormation:
         Console->evaluate("order($Order::Recipient, \"formation\");", true, 0, 0);
         m_selectedMapIcon = 0;
         break;
      case OrderDefend:
         Console->evaluatef("order($Order::Recipient, \"guard\", %d);", m_hoveredMapIcon->ownerObjectId);
         m_selectedMapIcon = 0;
         break;
      case OrderAttack:
         Console->evaluatef("order($Order::Recipient, \"attack\", %d);", m_hoveredMapIcon->ownerObjectId);
         m_selectedMapIcon = 0;
         break;
      default:
         Sfx::Manager::Play(manager, IDSFX_NO_TARGET);
         break;
   }
}

//@WRITTEN 0x005148f0 SimGui::HudMapView::getHelpTag
Int32 HudMapView::getHelpTag(float timeElapsed)
{
   if (m_draggingMap)
      return IDSTR_HLP_MAP_RIGHT_MOUSE_BTN;
   switch (getCurrentOrderType()) {
      case OrderCommand:
         if (m_hoveredMapIcon->recordCategory == 0)
            return IDSTR_HLP_MAP_COMMAND_SELF;
         return IDSTR_HLP_MAP_COMMAND_SQUADMATE;
      case OrderCannotSelect: return IDSTR_HLP_MAP_CANNOT_SELECT;
      case OrderDropNavMarker: return IDSTR_HLP_MAP_DROP_NAV_MARKER;
      case OrderGoto: return IDSTR_HLP_MAP_GOTO;
      case OrderJoinFormation: return IDSTR_HLP_MAP_JOIN_FORMATION;
      case OrderDefend: return IDSTR_HLP_MAP_DEFEND;
      case OrderAttack: return IDSTR_HLP_MAP_ATTACK;
      default: {
         Int32 seconds = (Int32)manager->getCurrentTime();
         Int32 phase = m_contactLabelBucketMode ? (seconds % 30) / 5 : (seconds % 25) / 5;
         switch (phase) {
            case 0: return IDSTR_HLP_MAP_CLICK_ON_SELF;
            case 1: return IDSTR_HLP_MAP_PRESS_DELETE;
            case 2: return IDSTR_HLP_MAP_RIGHT_MOUSE_BTN;
            case 3: return IDSTR_HLP_MAP_PRESS_ESCAPE;
            case 4: return IDSTR_HLP_NUMPAD_HOTKEY;
            default: return IDSTR_HLP_MAP_CLICK_ON_SQUAD;
         }
      }
   }
}

//@WRITTEN 0x00514a2c SimGui::HudMapView::onRightMouseDown
void HudMapView::onRightMouseDown(const Event &event)
{
   m_draggingMap = false;
   if (m_zoomAnimating || !mapExtentExceedsView()) {
      Responder::onRightMouseDown(event);
      return;
   }
   mouseLock();
   m_draggingMap = true;
   m_lastDragPosition = event.ptMouse;
}

//@WRITTEN 0x00514a84 SimGui::HudMapView::onRightMouseUp
void HudMapView::onRightMouseUp(const Event &event)
{
   m_draggingMap = false;
   if (m_zoomAnimating) {
      Responder::onRightMouseUp(event);
      return;
   }
   mouseUnlock();
}

//@WRITTEN 0x00514ab4 SimGui::HudMapView::onRightMouseDragged
void HudMapView::onRightMouseDragged(const Event &event)
{
   if (m_zoomAnimating || !m_draggingMap) {
      m_draggingMap = false;
      Responder::onRightMouseDragged(event);
      return;
   }
   Point2I delta = event.ptMouse;
   delta -= m_lastDragPosition;
   m_lastDragPosition = event.ptMouse;
   if (parent->extent.x < extent.x) {
      position.x += delta.x;
      if (parent->extent.x > position.x + extent.x)
         position.x = parent->extent.x - extent.x;
      if (position.x > 0)
         position.x = 0;
   }
   if (parent->extent.y < extent.y) {
      position.y += delta.y;
      if (parent->extent.y > position.y + extent.y)
         position.y = parent->extent.y - extent.y;
      if (position.y > 0)
         position.y = 0;
   }
   applyMapViewPosition();
}


//@WRITTEN 0x00514bc0 SimGui::HudMapView::onMouseMove
void HudMapView::onMouseMove(const Event &event)
{
   updateHoverSelection(false, globalToLocalCoord(event.ptMouse));
   Responder::onMouseMove(event);
}

//@WRITTEN 0x00514bec SimGui::HudMapView::write
Persistent::Base::Error HudMapView::write(StreamIO &sio, int version, int user)
{
   Int32 zero = 0;
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   return Control::write(sio, version, user);
}

//@WRITTEN 0x00514cd0 SimGui::HudMapView::read
Persistent::Base::Error HudMapView::read(StreamIO &sio, int version, int user)
{
   Int32 discard;
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   return Control::read(sio, version, user);
}

//@WRITTEN 0x00514d90 SimGui::HudMapView::inspectRead
void HudMapView::inspectRead(Inspect *insp)
{
   Control::inspectRead(insp);
}

//@WRITTEN 0x00514d98 SimGui::HudMapView::inspectWrite
void HudMapView::inspectWrite(Inspect *insp)
{
   Control::inspectWrite(insp);
}

} // namespace SimGui

//@WRITTEN 0x00514da0 freeCachedBitmapTable
void freeCachedBitmapTable()
{
   if( sMapBitmaps[ 0 ][ 0 ] )
   {
      for( int column = 0; column < 4; column++ )
         for( int row = 0; row < 4; row++ )
         {
            delete sMapBitmaps[ row ][ column ];
            sMapBitmaps[ row ][ column ] = 0;
         }
   }
}

// `ret 8`.  The terrain's height at a world position, 0.0 where there is none (empty tiles ignored).
//@WRITTEN 0x00514e7c getTerrainSurfaceHeight
float getTerrainSurfaceHeight( SimTerrain *terrain, Point2F pos )
{
   float h = 0.0f;
   if( terrain->getSurfaceHeight( pos, &h, true ) )
      return h;
   return 0.0f;
}

// 1,848 B (1,820 of code and the 28-byte constant pool).  The first call creates the sixteen bitmaps (palette
// index 0x7bb); then, with the origin at / f4, the "Building map" line, and the client world's SimTerrain (object id 8), every 4x4-pixel
// cell of every bitmap gets four sampled corner heights, bilinearly interpolated to sixteen, each stored as (height - min) / ((max - min) / 15) - 20.
// A world with no terrain only reads "$Gui::RebuildMap" (the result is discarded) and returns; a built map clears "$Gui::MapViewPrefSet" and blanks the
// three view variables.  The dynamic_cast to PlayerManager at the top is dead in the original function and kept (its result is never read).
//@WRITTEN 0x00514eac saveMapViewPrefs
void saveMapViewPrefs()
{
   if( sMapBitmaps[ 0 ][ 0 ] == 0 )
   {
      for( int i = 0; i < 4; i++ )
         for( int j = 0; j < 4; j++ )
         {
            sMapBitmaps[ j ][ i ] = GFXBitmap::create( 256, 256, 8 );
            sMapBitmaps[ j ][ i ]->paletteIndex = SS_HUD_MAP_TERRAIN_PALETTE_KEY;
         }
   }

   SimManager *mgr = SimGame::get()->getManager( SimGame::CLIENT );
   PlayerManager *pm = getPlayerManager( mgr );
   Point2F origin( getWorldBounds() );
   Console->printf( "Building map: %f, %f", origin.x, origin.y );

   SimTerrain *terrain = dynamic_cast<SimTerrain *>( mgr->findObject( 8 ) );
   if( terrain == 0 )
   {
      Console->getBoolVariable( "$Gui::RebuildMap", true );
      return;
   }

   GridFile *gf = terrain->getGridFile();
   GridRange<float> range = gf->getHeightRange();
   sMapMin = range.fMin;
   sMapMax = range.fMax;
   float scale = ( sMapMax - sMapMin ) * ( 1.0L / 15.0L );

   for( int r = 0; r < 4; r++ )
      for( int c = 0; c < 4; c++ )
         for( int y = 0; y < 256; y += 4 )
            for( int x = 0; x < 256; x += 4 )
            {
               float h[ 5 ][ 5 ];
               Point2F pos = Point2F( c * 2048.0f + origin.x + x * 8.0f, origin.y - r * 2048.0f - y * 8.0f );
               h[ 0 ][ 0 ] = getTerrainSurfaceHeight( terrain, pos );
               h[ 4 ][ 0 ] = getTerrainSurfaceHeight( terrain, Point2F( pos.x, pos.y - 32.0f ) );
               h[ 0 ][ 4 ] = getTerrainSurfaceHeight( terrain, Point2F( pos.x + 32.0f, pos.y ) );
               h[ 4 ][ 4 ] = getTerrainSurfaceHeight( terrain, Point2F( pos.x + 32.0f, pos.y - 32.0f ) );
               float step;
               LERP4( h[0][0], h[0][4], h[0][1], h[0][2], h[0][3] )
               LERP4( h[0][0], h[4][0], h[1][0], h[2][0], h[3][0] )
               LERP4( h[0][4], h[4][4], h[1][4], h[2][4], h[3][4] )
               LERP4( h[4][0], h[4][4], h[4][1], h[4][2], h[4][3] )
               LERP4( h[1][0], h[1][4], h[1][1], h[1][2], h[1][3] )
               LERP4( h[2][0], h[2][4], h[2][1], h[2][2], h[2][3] )
               LERP4( h[3][0], h[3][4], h[3][1], h[3][2], h[3][3] )
               for( int row = 0; row < 4; row++ )
                  for( int col = 0; col < 4; col++ )
                     sMapBitmaps[ r ][ c ]->pBits[ x + col + ( ( y + row ) << 8 ) ] =
                        (char) (int) ( ( h[ row ][ col ] - sMapMin ) / scale ) - 20;
            }

   Console->setBoolVariable( "$Gui::MapViewPrefSet", false );
   Console->setVariable( "$Gui::MapViewZoom", "" );
   Console->setVariable( "$Gui::MapViewPoxX", "" );
   Console->setVariable( "$Gui::MapViewPoxY", "" );
   sMapBuilt = true;
}


template class Vector< SimGui::HudMapView::Icon >;
template class Vector< SimGui::HudMapView::Icon * >;

#undef SS_HUD_MAP_OUTLINE_RING_CATEGORY
#undef SS_HUD_MAP_RING_SNAP
#undef SS_HUD_MAP_RING_ANGLE_STEP
#undef SS_HUD_MAP_RING_POINTS
#undef SS_HUD_MAP_RING_SLOT_CLEAR
#undef SS_HUD_MAP_RING_SLOT_SET
#undef SS_HUD_MAP_RING_PALETTE_KEY
#undef SS_HUD_MAP_GRID_SPACING
#undef SS_HUD_MAP_GRID_COLOR_SLOT
#undef SS_HUD_MAP_TERRAIN_PALETTE_KEY
#undef SS_HUD_MAP_INITIAL_EXTENT
#undef SS_HUD_MAP_OBJECT_LIST_INTERVAL
#undef SS_HUD_MAP_ZOOM_STEP_INTERVAL
#undef SS_HUD_MAP_BASE_EXTENT
#undef SS_HUD_MAP_DEFAULT_CENTER_CATEGORY
#undef SS_HUD_MAP_DEFAULT_CENTER_COORD
#undef SS_HUD_MAP_SCALE_STEP_FRACTION
#undef SS_HUD_MAP_DEFAULT_ZOOM_LEVEL
#undef SS_HUD_MAP_TILE_SIZE
#undef SS_HUD_MAP_NOT_SELECTABLE_CATEGORY
#undef SS_HUD_MAP_MAX_ZOOM_LEVEL
#undef SS_HUD_MAP_ZOOM_LEVEL_COUNT
namespace SimGui {
namespace {
}
} // namespace SimGui

