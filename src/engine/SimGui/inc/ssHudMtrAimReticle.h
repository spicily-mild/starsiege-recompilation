#ifndef _SSHUDMTRAIMRETICLE_H_
#define _SSHUDMTRAIMRETICLE_H_

//=================================================================================================
// SimGui::HudMtrAimReticle, 0x344 B (TaggedClass, persistent tag 'ESha',
// with its destructor and getClass), derived from
// HudMtrCtrl (0x298 B).
//
// The in-mission aim reticle: the lead indicator the selected weapon's intercept solution places on the screen,
// the brackets drawn around the tracked target, and the nav point and AI debug overlays.  The original TU is
// one run (the constructor first, then the overrides and their helpers in address order, then the
// DisplayItems element constructor and the inline comdat copies the TU shares with its neighbours).
//
// Where each fact comes from. Vtable overrides, from vtable_diff.py against HudMtrCtrl's: getClass
// (5), destructor (7), onAdd (13), onRender (30), setInteractive
// and setCanvasMeetsMinimumResolution slots. The destructor is implicit: its
// vector_delete_ldtc_ calls name the member type, RTTI 'SimGui::HudMtrAimReticle::DisplayItems[2]' (element
// destructor, which unlocks the two Resource members), then the base chain.
// Constructor read whole; the DisplayItems cells below are its stores, with the readers of each
// cell named in the .cpp where a reader was written.  m_leadSmoothed is the smoothed lead vector
// buildLeadIndicatorGeometry blends; m_trackedTarget the tracked target onRender compares
// against the vehicle's trackedTarget and m_targetTeam the team mask projectObjectToScreen stores
// and drawHudElementForMode switches on. The dirty flag is set when the tracked
// target changes and consumed by buildLeadIndicatorGeometry.
//=================================================================================================

#include <ssHudControls.h>

#include <g_surfac.h>
#include <m_rect.h>
#include <ts_camera.h>
#include <ts_vertex.h>
#include <ts_RenderContext.h>
#include <ssVehicleClass.h>

class Vehicle;
class SimObject;

namespace SimGui
{

class HudManager;

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrAimReticle
//-------------------------------------------------------------------------------------------------
class HudMtrAimReticle : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrAimReticle );

   // SimGui::HudMtrAimReticle::DisplayItems, 0x48 B (RTTI array type 'DisplayItems[2]', one per resolution).
   // The bitmap array tags and their loaded arrays, then the layout cells the constructor fills in index order
   // (`c<N>`) and the readers interpret.
   struct DisplayItems
   {
      Int32                       firstArrayTag;    // low 0x29815 / high 0x29813  (two bitmaps, loadHudElementResource)
      Int32                       secondArrayTag;   // low 0x29816 / high 0x29814  (three bitmaps)
      Resource<GFXBitmapArray>    firstArray;
      Resource<GFXBitmapArray>    secondArray;
      Point2I                     leadIconOffset;           // (-11, -13) / (-23, -26)  lead icon bitmap offset from the lead point
      Int32                       leadArrowTipY;            // lead pointer triangle: tip height (the tip is at x = 0)
      Int32                       leadArrowBaseY;           // lead pointer triangle: base corners' height
      Int32                       leadArrowHalfWidth;       // lead pointer triangle: base corners' half width
      Point2I                     leadDistanceTextOffset;   // (15, -19) / (18, -32)  range text offset from its right-aligned anchor
      Int32                       bracketThickness;         // bracket line thickness (drawHudElementForMode)
      Int32                       bracketArmLength;         // bracket arm length (drawHudElementForMode)
      Int32                       navLabelSideArrowLength;  // nav label: length of the side pointer, and padding added to half the text width
      Int32                       navLabelRaise;            // nav label: height above the marker's screen point (also the row height base)
      Int32                       navPointerWidth;          // nav label: width of the pointer triangle to the marker
      float                       navMarkerHeight;          // height above a nav marker (renderNavPointMarkers)
      Int32                       navLabelMinHalfWidth;     // nav label: minimum half width keeping the label off the viewport edge
   };

   DisplayItems   m_items[ ResourceSetCount ];     // RTTI member type DisplayItems[2]
   Point3F        m_leadSmoothed;                  // buildLeadIndicatorGeometry's blended lead vector
   Int32          m_leadUnreferenced[ 2 ];         // not read or written by any routine of the TU
   SimObject     *m_trackedTarget;                 // ctor 0; the vehicle's tracked target last seen by onRender
   Int32          m_targetTeam;                     // team mask of the tracked target (projectObjectToScreen); not written by the constructor

   HudMtrAimReticle();

   // The four margins projectObjectToScreen measures around the projected target and
   // drawHudElementForMode reads: the corner brackets sit this far from the target's screen point.
   struct ProjectedBounds
   {
      Point2F toMost;    // the margins from the projected centre out to the largest x and y corners
      Point2F toLeast;   // ... and back to the smallest x and y corners
   };

   // The reticle's own (non-virtual) routines.
   void computeHudProjection( Point2I *out );
   bool pointWithinMapExtent( const Point3F *point );
   void loadHudElementResource( Int32 index );
   bool buildLeadIndicatorGeometry( GFXSurface *surface, TS::Camera *camera, TS::PointArray *points,
                                    const Point3F *worldPoint, const Point3F *position, Point2I *leadAt );
   void projectHudIndicator( GFXSurface *surface, TS::Camera *camera, const Point3F *worldPoint, Point2I *aimAt );
   void renderAiDebugOverlay( GFXSurface *surface, TS::Camera *camera );
   void renderNavPointMarkers( GFXSurface *surface, TS::Camera *camera, Point2I *offset );
   bool projectObjectToScreen( TS::Camera *camera, TS::TransformedVertex *vertex, ProjectedBounds *bounds );
   bool drawHudElementForMode( GFXSurface *surface, TS::Camera *camera, TS::TransformedVertex *vertex,
                               const ProjectedBounds *bounds );

   // Overrides.
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   bool onAdd();
   // The reticle never takes the HUD cursor's interactive mode.
   virtual void setInteractive( bool on ) { m_isInteractive = false; }
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
};

// (renderNavPointMarkers' marker).  A filled triangle pointing down at (x, y), in the palette entry
// 0xf0 plus the contact's two state bits (objectFlags 27..28); its half-width is `size` plus a triangle wave of `time`
// (0, 1, 2, 3, 2, 1 over six steps at ten steps per second).  The third register argument is spilled and never read; `centre` and the floats are stacked in pascal order.
void drawPulsingContactTriangle( GFXSurface *surface, Sensor::Blip *blip, Int32 unused, Point2I centre, float size, float time );

}  // namespace SimGui

#endif
