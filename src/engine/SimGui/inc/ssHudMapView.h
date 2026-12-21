#ifndef _SS_HUD_MAP_VIEW_H_
#define _SS_HUD_MAP_VIEW_H_

#include <simGuiCtrl.h>
#include <g_barray.h>
#include <g_font.h>

class Vehicle;

namespace SimGui
{

// Original SimGui::HudMapView:, sizeof 0x250, direct Control
// base at +0. Its Responder secondary base is inherited from Control.
// Members below use only names/types established from constructor, member dtor
// records, and the concrete Icon producers/consumers. Unknown Icon words stay
// explicitly unidentified until their meanings are recovered.
// The constructor, destructor and registration ('HUmv') are in ssMapViewSave.cpp.
class HudMapView : public Control
{
public:
   struct Icon
   {
      UInt32 ownerObjectId;          // findMapRecordByOwner/cacheMapRecordByOwner key
      UInt32 mapFilterFlags;        // comparator orders bits 0x80000 and 0x1000
      Point2F mapPosition;          // normalized coordinates used to center the map
      Point2F worldPosition;        // world coordinates copied from the source object
      Point2I screenPosition;
      StringTableEntry displayTag;  // collector stores interned resolved tag; zero means inactive
      Int32 requestedLabelAnchor;
      Int32 selectedLabelAnchor;
      Point2I labelPosition;
      Point2I labelExtent;
      float sensorRange;             // collector stores converted sensor range
      UInt8 unclassifiedIconByte;   // producer zeros this byte; remaining meaning unresolved
      UInt32 teamMask;              // also chooses selected-map cursor family
      UInt8 hasSpecialMapAttribute;
      UInt32 recordCategory;        // zero participates in center fallback; category 5 is not selectable; semantic identity unresolved (natural alignment supplies three bytes after the preceding byte)
      UInt32 mapBoundsFlags;         // x/y outside 0..1024 bits choose edge bitmap and label anchor
      GFXBitmap *iconBitmap;        // anchor code reads its width and height
      GFXBitmap *alternateIconBitmap;
      UInt32 hitTestMode;             // query-derived mode consumed by map-cell hit test
   };

   DECLARE_PERSISTENT( HudMapView );

   HudMapView();
   // No user-declared destructor: the original one is the compiler's own, with no vtable-pointer
   // stores; the Resource members and the two Vector members use their normal C++ destructors.

   // Original ordinary helper methods used by MapViewDelegate's onMessage.
   void stepMapZoomLevel(bool zoomIn);
   Point2F mapCenterFromViewOffset(Point2I half);
   Point2I parentCellFromMapPoint(Point2F map);
   void centerMapViewOnDefaultIcon();
   void centerMapViewOnObject();
   void clearSelectedMapIcon();

   // Original helpers called from the render, layout and mouse paths.
   void recomputeMapItemScreenPositions();
   void applyMapViewPosition();
   float relaxAllIconAnchorsOnce();
   void iterateIconPlacementUntilStable();
   bool rectFitsWithinMapExtent(Point2I rectPosition, Point2I rectExtent);
   Point2I computeMapIconAnchor(Icon *icon, Int32 anchor);
   float computeMaxIconOverlapFraction(RectI *rect, Icon *self);
   float chooseMapIconAnchorAvoidingOverlap(Icon *icon);
   Int32 getCurrentOrderType();
   bool hitTestMapCell(GFXBitmap *bitmap, Int32 mode, Point2I cell);
   void updateHoverSelection(bool force, Point2I point);
   void copyMapIconPositionsFromSource(Vector<Icon> &source);
   Icon *findMapRecordByOwner(UInt32 ownerObjectId);
   void removeMapRecordByOwner(UInt32 ownerObjectId);
   void placeAllMapIconLabels();
   void measureMapIconLabel(Icon *icon);
   void collectActiveMapRecords(Vector<Icon> &out);
   void collectActiveMapRecordPointers(Vector<Icon *> &out);
   bool mapExtentExceedsView();
   void cacheMapRecordByOwner(Icon icon);
   bool getContactScreenPosition(Icon *icon, SimObject *obj, UInt32 category);
   void selectContactArtByKind(Icon *icon);
   void selectContactIconIndex(Icon *icon);
   void selectContactBitmapForType(Icon *icon);
   void collectSensorContactForMap(Icon *icon, SimObject *obj, UInt8 viewerTeam);
   void findNearestContainerForTask(Vehicle *task);
   void buildMapObjectList();
   void issueOrder(Point2F target);
   // The control-local cursor cell in map units at the current zoom scale; inlined by onMouseDown.
   Point2F mapPointFromLocalCell(const Point2I &cell)
   {
      Point2F map;
      map.x = static_cast<float>(cell.x) / m_mapScale;
      map.y = static_cast<float>(cell.y) / m_mapScale;
      return map;
   }
   Point2F worldPointFromLocalCell(Point2I cell);   // defined inline in ssMapViewSave.cpp
   // A map-unit point in control-local cells at the current zoom scale (inlined by the overlay and ring draws).
   Point2I screenCellFromMapPoint(Point2F map)
   {
      Point2I cell(static_cast<Int32>(map.x * m_mapScale), static_cast<Int32>(map.y * m_mapScale));
      return cell;
   }
   void renderMapWorldOverlay(GFXSurface *sfc, Point2I offset);   // grid lines in the world palette's map colour
   void drawSensorRangeRings(GFXSurface *sfc, Point2I offset);    // translucent sin/cos ring per sensor-range icon
   void drawCommandOrderMarkers(GFXSurface *sfc, Point2I offset);
   void drawTaskListEntries(GFXSurface *sfc, Point2I offset);
   void selectLayoutForResolution(GFXSurface *sfc, Point2I offset);
   void drawContactMarkerForTeam(GFXSurface *sfc, Icon *icon, Point2I offset, GFXFont *font);


   // Primary Control virtual overrides: signatures/order are inherited from
   // Control/SimGroup; method bodies remain separate recovery obligations.
   virtual Persistent::Base::Error read(StreamIO &sio, int version, int user);
   virtual Persistent::Base::Error write(StreamIO &sio, int version, int user);
   virtual void inspectRead(Inspect *insp);
   virtual void inspectWrite(Inspect *insp);
   virtual bool onAdd();
   virtual void onRemove();
   virtual void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   virtual void parentResized(const Point2I &oldParentExtent, const Point2I &newParentExtent);
   virtual Int32 getMouseCursorTag();
   virtual Int32 getHelpTag(float timeElapsed);
   virtual void onPreRender();
   virtual void onWake();

   // Responder overrides. The compiler supplies the secondary-base
   // vptr and adjusts each entry to this complete object.  Each takes a new slot of the primary vtable in
   // declaration order: onMouseMove after the three right-button ones.
   virtual void onMouseDown(const Event &event);
   virtual void onRightMouseDown(const Event &event);
   virtual void onRightMouseUp(const Event &event);
   virtual void onRightMouseDragged(const Event &event);
   virtual void onMouseMove(const Event &event);

private:
   Vector<Icon> m_icons;                    // Icon stride 0x60
   Vector<Icon *> m_iconPointers;
   bool m_contactLabelBucketMode;           // selects one of the observed label bucket widths
   // Natural 4-byte alignment supplies the gap before the next Resource.
   Resource<GFXBitmapArray> m_iconNav;             // mapIconNav.pba
   Resource<GFXBitmapArray> m_iconHerc;            // mapIconHerc.pba
   Resource<GFXBitmapArray> m_iconTank;            // mapIconTank.pba
   Resource<GFXBitmapArray> m_iconTurret;          // mapIconTurret.pba
   Resource<GFXBitmapArray> m_iconFlyer;           // mapIconFlyer.pba
   Resource<GFXBitmapArray> m_iconDrone;           // mapIconDrone.pba
   Resource<GFXBitmapArray> m_iconNavHigh;         // mapIconNav_h.pba
   Resource<GFXBitmapArray> m_iconHercHigh;        // mapIconHerc_h.pba
   Resource<GFXBitmapArray> m_iconTankHigh;        // mapIconTank_h.pba
   Resource<GFXBitmapArray> m_iconTurretHigh;      // mapIconTurret_h.pba (onAdd loads it with the Turret name)
   Resource<GFXBitmapArray> m_iconFlyerHigh;       // mapIconFlyer_h.pba
   Resource<GFXBitmapArray> m_iconDroneHigh;       // mapIconDrone_h.pba
   Resource<GFXBitmapArray> m_iconOutOfRange;      // mapIconOor.pba
   bool m_zoomAnimating;
   // Natural alignment supplies the gap before the next SimTime.
   SimTime m_lastZoomUpdateTime;
   SimTime m_lastObjectListUpdateTime;
   Int32 m_zoomLevel;                       // clamped 0..7
   float m_targetMapScale;
   float m_mapScale;
   float m_mapScaleStep;
   Point2F m_mapCenter;
   bool m_draggingMap;
   // Natural alignment supplies the gap before the next Point2I.
   Point2I m_lastDragPosition;
   bool m_positionNeedsUpdate;
   // Natural alignment supplies the gap before the next Resource.
   Resource<GFXFont> m_mapFontHigh;          // hud_high.pft
   Resource<GFXFont> m_mapFontLow;           // hud_low.pft
   Point2I m_lastHoverQueryPoint;           // last cursor point updateHoverSelection searched
   Icon *m_hoveredMapIcon;                   // hover picker stores Icon addresses
   Icon *m_selectedMapIcon;                  // selection, marker highlight, and cursor reads
};


} // namespace SimGui

#endif
