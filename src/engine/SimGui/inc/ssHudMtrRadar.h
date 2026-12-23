#ifndef _SSHUDMTRRADAR_H_
#define _SSHUDMTRRADAR_H_

//=================================================================================================
// SimGui::HudMtrRadar, 0x304 B (TaggedClass, persistent tag 'EShr', with its own vtable and
// responder vtable), derived from HudMtrCtrl (0x298 B).
//
// The radar / scope meter.  The original TU is the constructor first, then the bitmap-corner and
// gauge-geometry builders, then the overrides, then the per-resolution geometry array's static
// initialisers.  Its vtable overrides, against HudMtrCtrl's, are inspectRead (11), inspectWrite (12),
// onAdd (13), onRender (30), showHud, loadLayoutSettings, setHudDisplayMode, getHudDisplayMode and
// refreshHud, plus the destructor (implicit: the member vector_delete_ldtc_ of the bitmap array with
// its element destructor, then the base chain).
//
// Where each fact comes from: the constructor was read whole.  A 0x54-byte block is zeroed by a memset
// and read by onRender (a four-sample ring of the vehicle's speed and the text built from it); one
// member is the team-colour index (updateTeamColorIndex).  The two bitmap arrays are made by
// vector_new_ldtc_ (element size 4, count 2; the element constructor is Resource's `obj(NULL)`, and
// the destructor message names the type, RTTI 'Resource<GFXBitmapArray>[2]').  The two contact lists
// are the ones cacheTargetListAndRange caches (the vehicle's sensor contact vector and the vector
// buildMatchingObjectList returns).  The range is a float refreshed with the sensor record's
// detail-scaled range.
//
// The geometry array.  The radar owns the first of the HUD per-resolution tables, HudRadarGeometry[2],
// indexed by the resolution index of HudBaseCtrl (0x3db0 B each; the next table in the image,
// HudMtrShields', follows it).  Its static initialiser is vector_new_ldtc_ over HudRadarGeometry with
// its element constructor.  The constructor fills the cells below the first time it runs (a guard byte,
// set by buildAllHudGeometryTables and cleared by inspectRead).  Every cell the constructor writes is
// a typed member below; the cells the other routines of the TU write are typed where a writer was read.
//=================================================================================================

#include <ssHudControls.h>

#include <g_surfac.h>
#include <m_rect.h>
#include <ssVehicleClass.h>

namespace SimGui
{

// Three corner points of a rotated bitmap quad (0x18 B).  Its constructor is the empty 4-byte routine
// which the element constructors below call through vector_new_ldtc_.
class HudRadarCornerTriple
{
public:
   Point2F p0;
   Point2F p1;
   Point2F p2;
   HudRadarCornerTriple() {}
};

// the 0x40 B element of the first corner table -- two corner triples and a trailing
// float box whose (empty) constructor is inlined.
struct HudRadarCornerPair
{
   HudRadarCornerTriple triples[ 2 ];
   RectI                bounds;         // integer pixels: rotateTwoBitmapCornerPairs stores the anchors' Point2I here
};

// One resolution's table, 0x3db0 B.  Cell groups are in address order; the `c<N>` cells are the
// constructor's stores in index order, with floats where the stored dword is a float constant.
struct HudRadarGeometry
{
   struct Frame
   {
      float projectionScale;            // 150.0f (low) / 300.0f (high)
      Int32 c1, c2, c3;
      Point2I captionAnchor;            // onRender's sensor caption, relative to the control
      Point2I speedAnchor;              // onRender's speed readout
      Int32 c8, c9;                     // the control's origin shift onRender adds to its offset
      float c10;                        // 8.0f (low) / 0 (high)
   } frame;
   // The parts below each hold a member with a constructor, so each has a generated one, which
   // takes each part's address (seven `lea`s, three kept in registers, four in dead stack slots) and
   // builds the corner array inside it from there.
   struct Segments                      // written by updateRotatedBitmapCorners, read by drawThreeSegmentIndicator
   {
      Point2I corner, apex, tail;
   } segments;
   struct Ring
   {
      Int32 c0, c1, c2, c3, c4;
      float c5, c6;                     // sqrt( c0*c0 - (c1/2)^2 ), sqrt( c2*c2 - (c3/2)^2 )
      HudRadarCornerPair cornerPairs[ 120 ];
   } ring;
   struct Marker
   {
      Int32 c0, c1, c2;
      Point2I labelAnchor;              // renderPercentBar's caption, relative to the control
      Point2I valueAnchor;              // renderPercentBar's percentage (its right edge)
      float c7, c8;
      HudRadarCornerTriple corners[ 60 ];
   } marker;
   struct Pip
   {
      Int32 c0, c1, c2;
      HudRadarCornerTriple corners[ 120 ];
   } pip;
   struct Tick
   {
      Int32 c0, c1, c2;
      HudRadarCornerTriple corners[ 120 ];
   } tick;
   struct Needle
   {
      Int32 c0, c1, c2;
      float c3, c4;
      HudRadarCornerTriple corners[ 30 ];
   } needle;
   struct Box                           // written by the table build only
   {
      Point2I first, second;
   } box;
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrRadar
//-------------------------------------------------------------------------------------------------
class HudMtrRadar : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrRadar );

   // The 0x54-byte block, zeroed by the member constructor before the bitmap arrays are built.
   class SpeedReadout
   {
   public:
      Int32 sampleCount;
      float samples[ 4 ];
      char  text[ 64 ];
      SpeedReadout() { memset( this, 0, sizeof( SpeedReadout ) ); }
   };

   float                      m_range;
   SpeedReadout               m_speedReadout;
   Int32                      m_teamColorIndex;             // ctor -1
   Resource<GFXBitmapArray>   m_bitmaps[ ResourceSetCount ];
   Vector<Sensor::Blip>      *m_contacts;                   // ctor 0
   Vector<Sensor::Blip>      *m_targets;                    // not written by the constructor

   HudMtrRadar();

   // The radar's own (non-virtual) routines.
   float distanceToTargetObject( Sensor::Blip *blip );
   void rotateBitmapCorners( HudRadarCornerTriple *corners, Point2F *first, Point2F *second, Point2F *third,
                             float angle, Int32 index );
   void drawThreeSegmentIndicator( GFXSurface *surface, Point2I offset );
   void renderCenteredBitmap( GFXSurface *surface, Point2I offset );
   void drawHighlightOnPhase( GFXSurface *surface, Point2I at );
   void drawHighlightOffPhase( GFXSurface *surface, Point2I at );
   RectI mapWorldOffsetToHudPixels( GFXSurface *surface, Sensor::Blip *blip, Point2I offset, float cosine, float sine );
   void updateTeamColorIndex( GFXSurface *surface );
   Point2I computeBitmapCenteredAnchor( Int32 index, Point2F point );
   void drawTargetHudOverlay( GFXSurface *surface, Point2I offset, float cosine, float sine );
   void buildAllHudGeometryTables();
   void rotateThreeBitmapCornerPairs( Int32 pair, Int32 kind, float cosine, float sine, Point2F first, Point2F second,
                                      Point2F third, Int32 resolution );
   void rotateTwoBitmapCornerPairs( Int32 pair, Int32 resolution, float cosine, float sine, Point2F first,
                                    Point2F second );
   void buildMarkerCornerTable();
   void buildRingCornerTables();
   void buildNeedleCornerTable();
   void buildPipCornerTable();
   void buildTickCornerTable();
   void updateRotatedBitmapCorners( float b, float a );
   void renderPercentBar( GFXSurface *surface, Point2I offset, float value );
   void drawLinearGaugeBar( GFXSurface *surface, Point2I offset, float value );
   void drawRotatedHudPip( GFXSurface *surface, Int32 color, Point2I offset, float angle );
   void renderRotatedIndicator( GFXSurface *surface, Int32 color, Point2I offset, float angle );
   void drawRotatedTriangle( GFXSurface *surface, Point2F *first, Point2I offset, Point2F *second, Point2F *third, float angle );
   void drawRotatedHudGauge( GFXSurface *surface, Point2I offset, float angle );

   // Overrides.
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   virtual void showHud();
   virtual void refreshHud();
   virtual void loadLayoutSettings();
   virtual void setHudDisplayMode( Int32 mode );
   virtual Int32 getHudDisplayMode();
};

extern HudRadarGeometry gHudRadarGeometry[ 2 ];

}  // namespace SimGui

// ssVehicleClass.cpp: the sensor record's range for its current mode, scaled by its detail scale.

namespace SimGui
{

// The flashing corner brackets drawTargetHudOverlay draws around a damaged
// contact's marker (blip flag bit 26): `box` is the marker's bounds, `time` the manager clock, `resolution`
// the control's HudBaseCtrl resolution index.
void drawDamagedHudElement( GFXSurface *surface, Sensor::Blip *blip, Int32 resolution, RectI box, float time );

}  // namespace SimGui

#endif
