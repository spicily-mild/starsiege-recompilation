//
// ssHudMtrRadar.cpp -- SimGui::HudMtrRadar.  Layout and evidence:
// SimGui/inc/ssHudMtrRadar.h.
//
// Every override and helper is written, onRender last; see each function's marker for its byte-match state.
//
#include <simTerrain.h> // first: its .dtb and .dtf resource types' extensions open the string pool
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudMtrRadar.h>
#include <ssTeamRelation.h>
#include <simResource.h>
#include <esNavMarkerInline.h>
#include <staticBase.h>
#include <m_domain.h>        // stable build: acos guard for the target bearing
#line 17
#include <staticInterior.h>
#include <ssHercQuery.h>
#include <ssAiManeuver.h>
#include <ssTeamBalance.h>

// updateTeamColorIndex's constants: the four team palette entries run 0xf0..0xf3 (the HUD
// outline colours of HudMtrCtrl are the same run), 0xf9 is the neutral entry, and the radar has three bitmaps.
#define HUD_TEAM_COLOR_FIRST          0xf0
#define HUD_TEAM_COLOR_NEUTRAL        0xf9
#define HUD_TEAM_COLOR_BITMAP_COUNT   3

// renderCenteredBitmap's constants.
#define HUD_RADAR_SWEEP_TURN    6.283185307179586   // a full turn in radians, the double literal the original code multiplies by
#define HUD_RADAR_SWEEP_COLOR   0xf8                // palette entry of the sweep line

// The highlight animation's drawing constants.
#define HUD_HIGHLIGHT_COLOR           0xf5   // palette entry
#define HUD_HIGHLIGHT_LINE_INSET      20     // the line stops this far from both sides of the bitmap
#define HUD_HIGHLIGHT_BITMAP_INSET_X  10     // the stretched bitmap is inset by this horizontally ...
#define HUD_HIGHLIGHT_BITMAP_INSET_Y  20     // ... and by this vertically on each side

// mapWorldOffsetToHudPixels's contact type bits (the contact's objectFlags, SimObject type bits).
#define HUD_BLIP_TYPE_VEHICLE_LIKE    0x00000200   // = SS_OBJECT_IS_VEHICLE_LIKE
#define HUD_BLIP_TYPE_TURRET          0x00800000
#define HUD_BLIP_TYPE_LARGE           0x00080000

// computeBitmapCenteredAnchor's constants.
#define HUD_RADAR_TILT_COS     0.707106781    // cos( 45 degrees ), as the double literal the original code multiplies by
#define HUD_RADAR_MIN_DEPTH    0.1f

// drawDamagedHudElement's constants.
#define SS_HUD_DAMAGED_BOX_GROW         2       // the marker's box is grown by this on every side
#define SS_HUD_DAMAGED_STATE_SHIFT      27      // the contact's two state bits in its type flags
#define SS_HUD_DAMAGED_STATE_MASK       3
#define SS_HUD_DAMAGED_FIRST_COLOR      0xf0    // palette entry of state 0; the HUD meter outline colours are the same run
#define SS_HUD_DAMAGED_HIGH_RES_RATE    20.0f
#define SS_HUD_DAMAGED_PHASES           5
#define SS_HUD_DAMAGED_LOW_RES_RATE     10.0f
#define SS_HUD_DAMAGED_LOW_RES_PHASES   2

// drawTargetHudOverlay's constants.
#define HUD_BLIP_TYPE_DAMAGED         0x04000000   // the contact's type bit drawDamagedHudElement flashes for
#define HUD_TARGET_BRACKET_COLOR      0xfa         // palette entry of the box around the tracked and the ordered contact

// The geometry builders' constants.
#define HUD_RADAR_DEGREES_TO_RADIANS   0.017453292519943295   // pi / 180, the double literal the original code multiplies by
#define HUD_RADAR_RING_STEP_DEGREES    3                      // the ring's tick angle, a local of buildRingCornerTables
#define HUD_RADAR_RING_COUNT           0x78                   // ticks around the ring
#define HUD_RADAR_MARKER_COUNT         0x3c                   // marker corner quads
#define HUD_RADAR_NEEDLE_COUNT         0x1e                   // needle corner quads
#define HUD_RADAR_PIP_COUNT            0x78                   // pip corner quads
#define HUD_RADAR_TICK_COUNT           0x78                   // tick corner quads
#define HUD_RADAR_RING_INSET           2
#define HUD_RADAR_RING_DIAGONAL        0.7071


// drawRotatedHudGauge's constants.
#define HUD_RADAR_RADIANS_TO_DEGREES     57.29577951308232
#define HUD_RADAR_FULL_TURN              360.0f
#define HUD_RADAR_GAUGE_CELL_DEGREES     3                   // one of the 0x78 ring cells
#define HUD_RADAR_GAUGE_QUARTER_DEGREES  90
#define HUD_RADAR_GAUGE_LIT_COLOR        0xf6                // palette entry of the lit quad
#define HUD_RADAR_GAUGE_DIM_COLOR        0xf4                // palette entry of the other quads and the boxes

// renderPercentBar's constants.
#define HUD_RADAR_PERCENT_STEP           ( 1.0L / 59.0L )

// onRender's constants.
#define HUD_RADAR_HEADING_TURN            6.2831855f
#define HUD_RADAR_BITMAP_ALPHA            0.7f
#define HUD_RADAR_CAPTION_FORMAT          "%s %0.0fm"
#define HUD_RADAR_QUARTER_TURN            1.5707963267948966
#define HUD_RADAR_FULL_TURN_RADIANS       6.283185307179586
#define HUD_RADAR_TRACK_OFFSET            1.57f
#define HUD_RADAR_ORDER_PIP_COLOR         0xf6
#define HUD_RADAR_VEHICLE_PIP_COLOR       0xf2
#define HUD_BLIP_TYPE_TEAMED              0x00880200
#define HUD_RADAR_SPEED_BASE              0.93
#define HUD_RADAR_SPEED_MASS              4.0f
#define HUD_RADAR_SPEED_MASS_RANGE        21.0
#define HUD_RADAR_SPEED_SLOPE             ( HUD_RADAR_SPEED_BASE - 0.87 )
#define HUD_RADAR_METERS_PER_SECOND_TO_KPH 3.6f
#define HUD_RADAR_SPEED_SAMPLES           4                   // the speed readout's ring
#define HUD_RADAR_SPEED_FORMAT            "%0.0fKph"
#define HUD_CONTACT_TYPE_MASK             0x0220f000
#define HUD_CONTACT_TYPE_SHAPE            0x00001000
#define HUD_CONTACT_TYPE_INTERIOR         0x00002000
#define HUD_CONTACT_TYPE_VEHICLE_A        0x00004000
#define HUD_CONTACT_TYPE_VEHICLE_B        0x00008000
#define HUD_CONTACT_TYPE_VEHICLE_C        0x00200000
#define HUD_CONTACT_TYPE_VEHICLE_D        0x02000000
#define HUD_CONTACT_TARGET_QUERY          0x494

// drawLinearGaugeBar's step: the 80-bit literal.
#define HUD_RADAR_LINEAR_STEP            ( 1.0L / 29.0L )

// The speed readout's scale, latched on the vehicle the first time it is asked for.
inline float Vehicle::getSpeedScale()
{
   if( !hudSpeedScaleCached )
   {
      hudSpeedScaleCached = 1;
      hudSpeedScale = 1.0f / ( HUD_RADAR_SPEED_BASE - ( coefficient.mass - HUD_RADAR_SPEED_MASS ) / HUD_RADAR_SPEED_MASS_RANGE * HUD_RADAR_SPEED_SLOPE );
   }
   return hudSpeedScale;
}

// The throttle axis scaled by the vehicle's throttle scale.
inline float Vehicle::getThrottle()
{
   return throttleScale * controlAxes[ 1 ]->current;
}

namespace SimGui
{

static inline Int32 chordSquared( const Int32 &radius, const Int32 &width )
{
   Int32 t = radius * radius - ( width >> 1 ) * ( width >> 1 );
   return t;
}


// Set by buildAllHudGeometryTables, cleared by inspectRead.
bool gHudRadarTablesBuilt = 0;

HudRadarGeometry gHudRadarGeometry[ 2 ];

// The inlined distance helper of distanceToTargetObject: a copy of a, b subtracted in place,
// the copy measured with the approximate m_Point3F_lenf.
static inline float hudDistf( const Point3F *a, const Point3F *b )
{
   Point3F t = *a;
   t -= *b;
   return t.lenf();
}

// The speed readout's scale, latched on the vehicle the first time it is asked for: an inline whose result
// onRender loads before the speed factors.

//@WRITTEN 0x00516be4 SimGui::HudMtrRadar::HudMtrRadar
HudMtrRadar::HudMtrRadar()
{
   m_contacts = 0;
   m_resourceSets[ 0 ].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[ 1 ].fontTag = IDFNT_HUD_HIGH_RES;
   m_options.push_back( (OptionType) 8 );
   m_options.push_back( (OptionType) 7 );
   m_teamColorIndex = -1;
   if( !gHudRadarTablesBuilt )
   {
      gHudRadarGeometry[ 0 ].frame.projectionScale = 150.0f;
      gHudRadarGeometry[ 0 ].frame.c1 = 0x1c;
      gHudRadarGeometry[ 0 ].frame.c2 = 0x5a;
      gHudRadarGeometry[ 0 ].frame.c3 = -15;
      gHudRadarGeometry[ 0 ].frame.captionAnchor.x = 0x2f;
      gHudRadarGeometry[ 0 ].frame.captionAnchor.y = -7;
      gHudRadarGeometry[ 0 ].frame.speedAnchor.x = 2;
      gHudRadarGeometry[ 0 ].frame.speedAnchor.y = 0x1e;
      gHudRadarGeometry[ 0 ].frame.c8 = 0xc;
      gHudRadarGeometry[ 0 ].frame.c9 = 7;
      gHudRadarGeometry[ 0 ].frame.c10 = 8.0f;
      gHudRadarGeometry[ 0 ].ring.c0 = 0xf;
      gHudRadarGeometry[ 0 ].ring.c1 = 6;
      gHudRadarGeometry[ 0 ].ring.c2 = 7;
      gHudRadarGeometry[ 0 ].ring.c3 = 3;
      gHudRadarGeometry[ 0 ].ring.c4 = 6;
      gHudRadarGeometry[ 0 ].ring.c5 = (float) m_sqrt_( chordSquared( gHudRadarGeometry[ 0 ].ring.c0, gHudRadarGeometry[ 0 ].ring.c1 ) );
      gHudRadarGeometry[ 0 ].ring.c6 = (float) m_sqrt_( chordSquared( gHudRadarGeometry[ 0 ].ring.c2, gHudRadarGeometry[ 0 ].ring.c3 ) );
      gHudRadarGeometry[ 0 ].marker.c0 = 0xf;
      gHudRadarGeometry[ 0 ].marker.c1 = 4;
      gHudRadarGeometry[ 0 ].marker.c2 = 0x2b;
      gHudRadarGeometry[ 0 ].marker.labelAnchor.x = 0x4a;
      gHudRadarGeometry[ 0 ].marker.labelAnchor.y = 0x2a;
      gHudRadarGeometry[ 0 ].marker.valueAnchor.x = 0x67;
      gHudRadarGeometry[ 0 ].marker.valueAnchor.y = 0x32;
      gHudRadarGeometry[ 0 ].marker.c7 = 3.009f;
      gHudRadarGeometry[ 0 ].marker.c8 = 0.84f;
      gHudRadarGeometry[ 0 ].pip.c0 = 6;
      gHudRadarGeometry[ 0 ].pip.c1 = 2;
      gHudRadarGeometry[ 0 ].pip.c2 = 0x26;
      gHudRadarGeometry[ 0 ].tick.c0 = 3;
      gHudRadarGeometry[ 0 ].tick.c1 = 3;
      gHudRadarGeometry[ 0 ].tick.c2 = 0x1f;
      gHudRadarGeometry[ 0 ].needle.c0 = 0xb;
      gHudRadarGeometry[ 0 ].needle.c1 = 4;
      gHudRadarGeometry[ 0 ].needle.c2 = 0x2b;
      gHudRadarGeometry[ 0 ].needle.c3 = 4.3f;
      gHudRadarGeometry[ 0 ].needle.c4 = 5.4f;
      gHudRadarGeometry[ 0 ].box.first.x = 0xa;
      gHudRadarGeometry[ 0 ].box.first.y = 0x2a;
      gHudRadarGeometry[ 0 ].box.second.x = 0xa;
      gHudRadarGeometry[ 0 ].box.second.y = 0x32;

      gHudRadarGeometry[ 1 ].frame.projectionScale = 300.0f;
      gHudRadarGeometry[ 1 ].frame.c1 = 0x42;
      gHudRadarGeometry[ 1 ].frame.c2 = 0xce;
      gHudRadarGeometry[ 1 ].frame.c3 = -32;
      gHudRadarGeometry[ 1 ].frame.captionAnchor.x = 0x5b;
      gHudRadarGeometry[ 1 ].frame.captionAnchor.y = -10;
      gHudRadarGeometry[ 1 ].frame.speedAnchor.x = -12;
      gHudRadarGeometry[ 1 ].frame.speedAnchor.y = 0x1c;
      gHudRadarGeometry[ 1 ].frame.c8 = 0x23;
      gHudRadarGeometry[ 1 ].frame.c9 = 0xa;
      gHudRadarGeometry[ 1 ].frame.c10 = 0.0f;
      gHudRadarGeometry[ 1 ].ring.c0 = 0x1f;
      gHudRadarGeometry[ 1 ].ring.c1 = 0xb;
      gHudRadarGeometry[ 1 ].ring.c2 = 0xe;
      gHudRadarGeometry[ 1 ].ring.c3 = 6;
      gHudRadarGeometry[ 1 ].ring.c4 = 0xc;
      gHudRadarGeometry[ 1 ].ring.c5 = (float) m_sqrt_( chordSquared( gHudRadarGeometry[ 1 ].ring.c0, gHudRadarGeometry[ 1 ].ring.c1 ) );
      gHudRadarGeometry[ 1 ].ring.c6 = (float) m_sqrt_( chordSquared( gHudRadarGeometry[ 1 ].ring.c2, gHudRadarGeometry[ 1 ].ring.c3 ) );
      gHudRadarGeometry[ 1 ].marker.c0 = 0x1e;
      gHudRadarGeometry[ 1 ].marker.c1 = 8;
      gHudRadarGeometry[ 1 ].marker.c2 = 0x5f;
      gHudRadarGeometry[ 1 ].marker.labelAnchor.x = 0x99;
      gHudRadarGeometry[ 1 ].marker.labelAnchor.y = 0x69;
      gHudRadarGeometry[ 1 ].marker.valueAnchor.x = 0xbe;
      gHudRadarGeometry[ 1 ].marker.valueAnchor.y = 0x74;
      gHudRadarGeometry[ 1 ].marker.c7 = 3.032f;
      gHudRadarGeometry[ 1 ].marker.c8 = 0.84f;
      gHudRadarGeometry[ 1 ].pip.c0 = 0xd;
      gHudRadarGeometry[ 1 ].pip.c1 = 4;
      gHudRadarGeometry[ 1 ].pip.c2 = 0x56;
      gHudRadarGeometry[ 1 ].tick.c0 = 7;
      gHudRadarGeometry[ 1 ].tick.c1 = 6;
      gHudRadarGeometry[ 1 ].tick.c2 = 0x48;
      gHudRadarGeometry[ 1 ].needle.c0 = 0x17;
      gHudRadarGeometry[ 1 ].needle.c1 = 9;
      gHudRadarGeometry[ 1 ].needle.c2 = 0x5e;
      gHudRadarGeometry[ 1 ].needle.c3 = 4.3f;
      gHudRadarGeometry[ 1 ].needle.c4 = 5.4f;
      gHudRadarGeometry[ 1 ].box.first.x = 0xf;
      gHudRadarGeometry[ 1 ].box.first.y = 0x69;
      gHudRadarGeometry[ 1 ].box.second.x = 0xf;
      gHudRadarGeometry[ 1 ].box.second.y = 0x74;
   }
}

//---------------------------------------------------------------------------------------------
// The radar's pixel position of a point `point.x` to the side and `point.y` ahead, for the
// resolution `index`: the point is tilted by 45 degrees, perspective-divided by (tilted height + the table's
// projection scale; floored at 0.1), scaled back by the projection scale, recentred on the frame and
// flipped against the first bitmap's height.
//@WRITTEN 0x00517088 SimGui::HudMtrRadar::computeBitmapCenteredAnchor
Point2I HudMtrRadar::computeBitmapCenteredAnchor( Int32 index, Point2F point )
{
   float tilted = point.y * HUD_RADAR_TILT_COS;
   Point3F p( point.x, tilted, tilted + gHudRadarGeometry[ index ].frame.projectionScale );
   if( p.z < HUD_RADAR_MIN_DEPTH )
      p.z = HUD_RADAR_MIN_DEPTH;
   Point2I anchor;
   anchor.x = (Int32) ( p.x / p.z * gHudRadarGeometry[ index ].frame.projectionScale );
   anchor.y = (Int32) ( p.y / p.z * gHudRadarGeometry[ index ].frame.projectionScale );
   anchor.x += gHudRadarGeometry[ index ].frame.c2 >> 1;
   anchor.y = m_bitmaps[ index ]->getBitmap( 0 )->height - anchor.y + gHudRadarGeometry[ index ].frame.c3;
   return anchor;
}

//---------------------------------------------------------------------------------------------
// One frame of the lit highlight animation (HudMtrCtrl's phase mode 1), drawn over the first
// bitmap placed at `at`: a point at the centre, a line across it, then the bitmap stretched inwards; the last
// frame (5) ends the animation.
//@WRITTEN 0x005171d4 SimGui::HudMtrRadar::drawHighlightOnPhase
void HudMtrRadar::drawHighlightOnPhase( GFXSurface *surface, Point2I at )
{
   GFXBitmap *bitmap = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( 0 );
   switch( m_phaseIndex )
   {
      case PhaseStage1A:
      case PhaseStage1B:
      {
         Point2I center( at.x + ( bitmap->width >> 1 ), at.y + ( bitmap->height >> 1 ) );
         surface->drawPoint2d( &center, HUD_HIGHLIGHT_COLOR );
         break;
      }
      case PhaseStage2A:
      case PhaseStage2B:
      {
         Point2I from( at.x + HUD_HIGHLIGHT_LINE_INSET, at.y + ( bitmap->height >> 1 ) );
         Point2I to( at.x + bitmap->width - HUD_HIGHLIGHT_LINE_INSET, from.y );
         surface->drawLine2d( &from, &to, HUD_HIGHLIGHT_COLOR );
         break;
      }
      case PhaseStage3A:
      case PhaseStage3B:
      {
         Point2I position( at.x + HUD_HIGHLIGHT_BITMAP_INSET_X, at.y + HUD_HIGHLIGHT_BITMAP_INSET_Y );
         Point2I stretch( bitmap->width - 2 * HUD_HIGHLIGHT_BITMAP_INSET_X,
                          bitmap->height - 2 * HUD_HIGHLIGHT_BITMAP_INSET_Y );
         surface->drawBitmap2d( bitmap, &position, &stretch, GFX_FLIP_NONE );
      }
      case PhaseEnd:
         if( m_phaseIndex == PhaseStage3B )
            m_phaseMode = 0;
         break;
   }
}

//---------------------------------------------------------------------------------------------
// The same frames in the opposite order for the unlit animation (phase mode 2): the stretched
// bitmap, the line, the point; the animation ends after frame 6 by clearing the phase mode and hiding the control.
//@WRITTEN 0x005172fc SimGui::HudMtrRadar::drawHighlightOffPhase
void HudMtrRadar::drawHighlightOffPhase( GFXSurface *surface, Point2I at )
{
   GFXBitmap *bitmap = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( 0 );
   switch( m_phaseIndex )
   {
      case PhaseStage1A:
      case PhaseStage1B:
      {
         Point2I position( at.x + HUD_HIGHLIGHT_BITMAP_INSET_X, at.y + HUD_HIGHLIGHT_BITMAP_INSET_Y );
         Point2I stretch( bitmap->width - 2 * HUD_HIGHLIGHT_BITMAP_INSET_X,
                          bitmap->height - 2 * HUD_HIGHLIGHT_BITMAP_INSET_Y );
         surface->drawBitmap2d( bitmap, &position, &stretch, GFX_FLIP_NONE );
         break;
      }
      case PhaseStage2A:
      case PhaseStage2B:
      {
         Point2I from( at.x + HUD_HIGHLIGHT_LINE_INSET, at.y + ( bitmap->height >> 1 ) );
         Point2I to( at.x + bitmap->width - HUD_HIGHLIGHT_LINE_INSET, from.y );
         surface->drawLine2d( &from, &to, HUD_HIGHLIGHT_COLOR );
         break;
      }
      case PhaseStage3A:
      case PhaseStage3B:
      {
         Point2I center( at.x + ( bitmap->width >> 1 ), at.y + ( bitmap->height >> 1 ) );
         surface->drawPoint2d( &center, HUD_HIGHLIGHT_COLOR );
         break;
      }
      case PhaseEnd:
         m_phaseMode = 0;
         setVisible( false );
         break;
   }
}

// Once: all five corner tables.
//@WRITTEN 0x0051742c SimGui::HudMtrRadar::buildAllHudGeometryTables
void HudMtrRadar::buildAllHudGeometryTables()
{
   if( !gHudRadarTablesBuilt )
   {
      gHudRadarTablesBuilt = true;
      buildRingCornerTables();
      buildMarkerCornerTable();
      buildNeedleCornerTable();
      buildPipCornerTable();
      buildTickCornerTable();
   }
}

//---------------------------------------------------------------------------------------------
// The three points rotated by `angle`, raised by half the frame's height cell, mapped through
// computeBitmapCenteredAnchor for resolution `index` and stored as the quad's three float corner pairs.
//@WRITTEN 0x00517464 SimGui::HudMtrRadar::rotateBitmapCorners
void HudMtrRadar::rotateBitmapCorners( HudRadarCornerTriple *corners, Point2F *first, Point2F *second, Point2F *third,
                                       float angle, Int32 index )
{
   Point2F a, b, c;
   Point2I anchorA, anchorB, anchorC;
   float cosine, sine;
   cosine = cos( angle );
   sine = sin( angle );
   a.set( first->x * cosine + first->y * sine, -first->x * sine + first->y * cosine );
   b.set( second->x * cosine + second->y * sine, -second->x * sine + second->y * cosine );
   c.set( third->x * cosine + third->y * sine, -third->x * sine + third->y * cosine );
   Int32 half = gHudRadarGeometry[ index ].frame.c2 >> 1;
   a.y += half;
   b.y += half;
   c.y += half;
   anchorA = computeBitmapCenteredAnchor( index, a );
   anchorB = computeBitmapCenteredAnchor( index, b );
   anchorC = computeBitmapCenteredAnchor( index, c );
   corners->p0.set( (float) anchorA.x, (float) anchorA.y );
   corners->p1.set( (float) anchorB.x, (float) anchorB.y );
   corners->p2.set( (float) anchorC.x, (float) anchorC.y );
}

// Three points rotated by the angle (given as its cosine and sine), raised by half the frame's height cell, mapped
// through computeBitmapCenteredAnchor for `resolution`, and stored as the float corners of the pair's `kind` triple.
//@WRITTEN 0x00517664 SimGui::HudMtrRadar::rotateThreeBitmapCornerPairs
void HudMtrRadar::rotateThreeBitmapCornerPairs( Int32 pair, Int32 kind, float cosine, float sine, Point2F first, Point2F second,
                                                Point2F third, Int32 resolution )
{
   Point2F a, b, c;
   Point2I anchorA, anchorB, anchorC;
   a.set( first.x * cosine + first.y * sine, -first.x * sine + first.y * cosine );
   b.set( second.x * cosine + second.y * sine, -second.x * sine + second.y * cosine );
   c.set( third.x * cosine + third.y * sine, -third.x * sine + third.y * cosine );
   Int32 half = gHudRadarGeometry[ resolution ].frame.c2 >> 1;
   a.y += half;
   b.y += half;
   c.y += half;
   anchorA = computeBitmapCenteredAnchor( resolution, a );
   anchorB = computeBitmapCenteredAnchor( resolution, b );
   anchorC = computeBitmapCenteredAnchor( resolution, c );
   gHudRadarGeometry[ resolution ].ring.cornerPairs[ pair ].triples[ kind ].p0.set( (float) anchorA.x, (float) anchorA.y );
   gHudRadarGeometry[ resolution ].ring.cornerPairs[ pair ].triples[ kind ].p1.set( (float) anchorB.x, (float) anchorB.y );
   gHudRadarGeometry[ resolution ].ring.cornerPairs[ pair ].triples[ kind ].p2.set( (float) anchorC.x, (float) anchorC.y );
}

// Two points rotated, raised, anchored, and stored as the integer corners of the pair's bounds.
//@WRITTEN 0x00517890 SimGui::HudMtrRadar::rotateTwoBitmapCornerPairs
void HudMtrRadar::rotateTwoBitmapCornerPairs( Int32 pair, Int32 resolution, float cosine, float sine, Point2F first, Point2F second )
{
   Point2F a, b;
   a.set( first.x * cosine + first.y * sine, -first.x * sine + first.y * cosine );
   b.set( second.x * cosine + second.y * sine, -second.x * sine + second.y * cosine );
   Int32 half = gHudRadarGeometry[ resolution ].frame.c2 >> 1;
   a.y += half;
   b.y += half;
   gHudRadarGeometry[ resolution ].ring.cornerPairs[ pair ].bounds.upperL = computeBitmapCenteredAnchor( resolution, a );
   gHudRadarGeometry[ resolution ].ring.cornerPairs[ pair ].bounds.lowerR = computeBitmapCenteredAnchor( resolution, b );
}

// The marker's sixty corner quads, per resolution: the marker's three points swept from its start angle by equal steps.
//@WRITTEN 0x005179ac SimGui::HudMtrRadar::buildMarkerCornerTable
void HudMtrRadar::buildMarkerCornerTable()
{
   for( Int32 resolution = 0; resolution < 2; resolution++ )
   {
      Point2F top, right, left;
      float span = gHudRadarGeometry[ resolution ].marker.c7 - gHudRadarGeometry[ resolution ].marker.c8;
      float step = (float) ( 1.0L / ( HUD_RADAR_MARKER_COUNT - 1 ) * span );
      float angle = gHudRadarGeometry[ resolution ].marker.c7;
      float height = (float) ( gHudRadarGeometry[ resolution ].marker.c2 + gHudRadarGeometry[ resolution ].marker.c0 );
      top.x = 0;
      top.y = height;
      float rightX = (float) ( gHudRadarGeometry[ resolution ].marker.c1 >> 1 );
      float rightY = (float) gHudRadarGeometry[ resolution ].marker.c2;
      right.x = rightX;
      right.y = rightY;
      float leftX = -right.x;
      float leftY = right.y;
      left.x = leftX;
      left.y = leftY;
      for( Int32 i = 0; i < HUD_RADAR_MARKER_COUNT; i++, angle -= step )
         rotateBitmapCorners( &gHudRadarGeometry[ resolution ].marker.corners[ i ], &top, &right, &left, angle, resolution );
   }
}

// The ring's 120 ticks per resolution: three corner triples (kinds 0 and 1) and the integer bounds (rotateTwo).
//@WRITTEN 0x00517ac4 SimGui::HudMtrRadar::buildRingCornerTables
void HudMtrRadar::buildRingCornerTables()
{
   Int32 degrees = HUD_RADAR_RING_STEP_DEGREES;
   for( Int32 resolution = 0; resolution < 2; resolution++ )
   {
      for( Int32 i = 0; i < HUD_RADAR_RING_COUNT; i++ )
      {
         Point2F first, second, third;
         float cosine = cos( i * degrees * HUD_RADAR_DEGREES_TO_RADIANS );
         float sine = sin( i * degrees * HUD_RADAR_DEGREES_TO_RADIANS );
         float topY = (float) ( gHudRadarGeometry[ resolution ].frame.c1 - gHudRadarGeometry[ resolution ].ring.c0 + HUD_RADAR_RING_INSET );
         first.x = 0;
         first.y = topY;
         float rightX = (float) ( gHudRadarGeometry[ resolution ].ring.c1 >> 1 );
         float rightY = gHudRadarGeometry[ resolution ].ring.c5 + first.y;
         second.x = rightX;
         second.y = rightY;
         float leftX = -second.x;
         float leftY = second.y;
         third.x = leftX;
         third.y = leftY;
         rotateThreeBitmapCornerPairs( i, 0, cosine, sine, first, third, second, resolution );
         float sideX = (float) ( gHudRadarGeometry[ resolution ].frame.c1 - gHudRadarGeometry[ resolution ].ring.c2 + HUD_RADAR_RING_INSET );
         first.x = sideX;
         first.y = 0;
         float farRightX = first.x + gHudRadarGeometry[ resolution ].ring.c6;
         float farRightY = (float) ( gHudRadarGeometry[ resolution ].ring.c3 >> 1 );
         second.x = farRightX;
         second.y = farRightY;
         float farLeftX = second.x;
         float farLeftY = -second.y;
         third.x = farLeftX;
         third.y = farLeftY;
         rotateThreeBitmapCornerPairs( i, 1, cosine, sine, first, second, third, resolution );
         float diagonalX = -gHudRadarGeometry[ resolution ].frame.c1 * HUD_RADAR_RING_DIAGONAL;
         float diagonalY = gHudRadarGeometry[ resolution ].frame.c1 * HUD_RADAR_RING_DIAGONAL;
         first.x = diagonalX;
         first.y = diagonalY;
         float endX = gHudRadarGeometry[ resolution ].ring.c4 * HUD_RADAR_RING_DIAGONAL + first.x;
         float endY = first.y - gHudRadarGeometry[ resolution ].ring.c4 * HUD_RADAR_RING_DIAGONAL;
         second.x = endX;
         second.y = endY;
         rotateTwoBitmapCornerPairs( i, resolution, cosine, sine, first, second );
      }
   }
}

// The needle's thirty corner quads per resolution, swept upward from its start angle.
//@WRITTEN 0x00517d84 SimGui::HudMtrRadar::buildNeedleCornerTable
void HudMtrRadar::buildNeedleCornerTable()
{
   for( Int32 resolution = 0; resolution < 2; resolution++ )
   {
      Point2F top, right, left;
      float span = gHudRadarGeometry[ resolution ].needle.c4 - gHudRadarGeometry[ resolution ].needle.c3;
      float step = (float) ( 1.0L / ( HUD_RADAR_NEEDLE_COUNT - 1 ) * span );
      float angle = gHudRadarGeometry[ resolution ].needle.c3;
      float height = (float) ( gHudRadarGeometry[ resolution ].needle.c2 + gHudRadarGeometry[ resolution ].needle.c0 );
      top.x = 0;
      top.y = height;
      float rightX = (float) ( gHudRadarGeometry[ resolution ].needle.c1 >> 1 );
      float rightY = (float) gHudRadarGeometry[ resolution ].needle.c2;
      right.x = rightX;
      right.y = rightY;
      float leftX = -right.x;
      float leftY = right.y;
      left.x = leftX;
      left.y = leftY;
      for( Int32 i = 0; i < HUD_RADAR_NEEDLE_COUNT; i++, angle += step )
         rotateBitmapCorners( &gHudRadarGeometry[ resolution ].needle.corners[ i ], &top, &right, &left, angle, resolution );
   }
}

// The pip's 120 corner quads per resolution, one every three degrees.
//@WRITTEN 0x00517e9c SimGui::HudMtrRadar::buildPipCornerTable
void HudMtrRadar::buildPipCornerTable()
{
   for( Int32 resolution = 0; resolution < 2; resolution++ )
   {
      Point2F top, right, left;
      float angle = 0;
      float topY = (float) gHudRadarGeometry[ resolution ].pip.c2;
      top.x = 0;
      top.y = topY;
      float rightX = (float) -gHudRadarGeometry[ resolution ].pip.c1;
      float rightY = top.y - gHudRadarGeometry[ resolution ].pip.c0;
      right.x = rightX;
      right.y = rightY;
      float leftX = -right.x;
      float leftY = right.y;
      left.x = leftX;
      left.y = leftY;
      for( Int32 degrees = HUD_RADAR_RING_STEP_DEGREES, i = 0; i < HUD_RADAR_PIP_COUNT; i++ )
      {
         angle = (float) ( i * degrees * HUD_RADAR_DEGREES_TO_RADIANS );
         rotateBitmapCorners( &gHudRadarGeometry[ resolution ].pip.corners[ i ], &left, &right, &top, angle, resolution );
      }
   }
}

// The tick's 120 corner quads per resolution, one every three degrees.
//@WRITTEN 0x00517f98 SimGui::HudMtrRadar::buildTickCornerTable
void HudMtrRadar::buildTickCornerTable()
{
   for( Int32 resolution = 0; resolution < 2; resolution++ )
   {
      Point2F top, right, left;
      float angle = 0;
      float topY = (float) gHudRadarGeometry[ resolution ].tick.c2;
      top.x = 0;
      top.y = topY;
      float rightX = (float) gHudRadarGeometry[ resolution ].tick.c1;
      float rightY = (float) gHudRadarGeometry[ resolution ].tick.c0 + top.y;
      right.x = rightX;
      right.y = rightY;
      float leftX = -right.x;
      float leftY = right.y;
      left.x = leftX;
      left.y = leftY;
      for( Int32 degrees = HUD_RADAR_RING_STEP_DEGREES, i = 0; i < HUD_RADAR_TICK_COUNT; i++ )
      {
         angle = (float) ( i * degrees * HUD_RADAR_DEGREES_TO_RADIANS );
         rotateBitmapCorners( &gHudRadarGeometry[ resolution ].tick.corners[ i ], &left, &right, &top, angle, resolution );
      }
   }
}

// The arguments and resolution updateRotatedBitmapCorners last built the
// indicator corners for.  The second float starts at 1232143232.0f so the first call never matches.
static float gHudRadarLastAngleB = 0.0f;
static float gHudRadarLastAngleA = 1232143232.0f;
static Int32 gHudRadarLastResolution = 0;

//---------------------------------------------------------------------------------------------
// The three-segment indicator's corner, apex and tail anchors (drawThreeSegmentIndicator's
// inputs): the sweep's centre (0, half the frame's height cell) plus the ring radius at (b + a) and (a - b)
// radians, each mapped through computeBitmapCenteredAnchor.  Rebuilt only when either angle or the resolution
// changed since the last call.
//@WRITTEN 0x00518088 SimGui::HudMtrRadar::updateRotatedBitmapCorners
void HudMtrRadar::updateRotatedBitmapCorners( float b, float a )
{
   if( gHudRadarLastAngleB == b && gHudRadarLastAngleA == a && gHudRadarLastResolution == m_canvasMeetsMinimumResolution )
      return;
   gHudRadarLastAngleB = b;
   gHudRadarLastAngleA = a;
   gHudRadarLastResolution = m_canvasMeetsMinimumResolution;
   Point2F center( 0.0f, (float) ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c2 >> 1 ) );
   Point2F p1, p2;
   p1.x = -sin( b + a ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   p1.y = cos( b + a ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   p2.x = -sin( -b + a ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   p2.y = cos( -b + a ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   p1.x += center.x;
   p1.y += center.y;
   p2.x += center.x;
   p2.y += center.y;
   gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.corner = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, p1 );
   gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.apex = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, p2 );
   gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.tail = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, center );
}

//@WRITTEN 0x00518304 SimGui::HudMtrRadar::refreshHud
void HudMtrRadar::refreshHud()
{
   if( m_watchedVehicle )
   {
      m_contacts = &m_watchedVehicle->sensorRecord.contacts;
      m_targets = m_watchedVehicle->buildMatchingObjectList( true );
      m_range = m_watchedVehicle->sensorRecord.recordScaledRange();
   }
}

// The base shows the meter, then the same caching.
//@WRITTEN 0x00518348 SimGui::HudMtrRadar::showHud
void HudMtrRadar::showHud()
{
   Parent::showHud();
   if( m_watchedVehicle )
   {
      m_contacts = &m_watchedVehicle->sensorRecord.contacts;
      m_targets = m_watchedVehicle->buildMatchingObjectList( true );
      m_range = m_watchedVehicle->sensorRecord.recordScaledRange();
   }
}

//---------------------------------------------------------------------------------------------
// The indicator's three corner points for the resolution, moved by the control's offset and joined
// corner to tail and tail to apex.
//@WRITTEN 0x00518394 SimGui::HudMtrRadar::drawThreeSegmentIndicator
void HudMtrRadar::drawThreeSegmentIndicator( GFXSurface *surface, Point2I offset )
{
   Point2I corner = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.corner;
   Point2I apex = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.apex;
   Point2I tail = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].segments.tail;
   corner.x += offset.x;
   corner.y += offset.y;
   apex.x += offset.x;
   apex.y += offset.y;
   tail.x += offset.x;
   tail.y += offset.y;
   surface->drawLine2d( &corner, &tail, HUD_HIGHLIGHT_COLOR );
   surface->drawLine2d( &tail, &apex, HUD_HIGHLIGHT_COLOR );
}

//---------------------------------------------------------------------------------------------
// The sweeping needle: from the radar's centre to the point a full turn of the sensor record's
// timer (scaled by the record's detail scale) has carried round at the ring's radius, both through
// computeBitmapCenteredAnchor and moved by the control's offset, as a line in palette entry 0xf8.
//@WRITTEN 0x00518468 SimGui::HudMtrRadar::renderCenteredBitmap
void HudMtrRadar::renderCenteredBitmap( GFXSurface *surface, Point2I offset )
{
   Point2F center( 0.0f, (float) ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c2 >> 1 ) );
   Sensor *sensor = &m_watchedVehicle->sensorRecord;
   Point2F tip;
   double angle = ( 1.0f - sensor->sweepTimer.getElapsed() * sensor->sweepRate ) * HUD_RADAR_SWEEP_TURN;
   tip.x = -sin( angle ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   tip.y = cos( angle ) * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1;
   tip.x += center.x;
   tip.y += center.y;
   Point2I tipAnchor = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, tip );
   Point2I centerAnchor = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, center );
   tipAnchor.x += offset.x;
   tipAnchor.y += offset.y;
   centerAnchor.x += offset.x;
   centerAnchor.y += offset.y;
   surface->drawLine2d( &tipAnchor, &centerAnchor, HUD_RADAR_SWEEP_COLOR );
}

//---------------------------------------------------------------------------------------------
// The rotating bezel gauge: `angle` (radians) as degrees wrapped into one turn, the cell it
// falls in (HUD_RADAR_GAUGE_CELL_DEGREES per cell of the 0x78-cell ring), one lit quad from the cell's first corner
// triple in palette entry 0xf6, then three dim quads from the second triple of the cell and the next two quarter-turns
// round in 0xf4, and the four boxes of the quarter-turn cells in 0xf4.
//@WRITTEN 0x005185c4 SimGui::HudMtrRadar::drawRotatedHudGauge
void HudMtrRadar::drawRotatedHudGauge( GFXSurface *surface, Point2I offset, float angle )
{
   float degrees = angle * HUD_RADAR_RADIANS_TO_DEGREES;
   while( degrees > HUD_RADAR_FULL_TURN )
      degrees -= HUD_RADAR_FULL_TURN;
   while( degrees < 0.0f )
      degrees += HUD_RADAR_FULL_TURN;
   Int32 cellDegrees = HUD_RADAR_GAUGE_CELL_DEGREES;
   Int32 cell = (Int32) ( degrees / cellDegrees );
   Int32 quarter = HUD_RADAR_GAUGE_QUARTER_DEGREES / cellDegrees;
   Point3F v1, v2, v3;

   surface->setFillColor( HUD_RADAR_GAUGE_LIT_COLOR );
   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p0.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p0.y, 1.0f );
   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p1.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p1.y, 1.0f );
   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p2.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].triples[ 0 ].p2.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();

   surface->setFillColor( HUD_RADAR_GAUGE_DIM_COLOR );
   Int32 dim = cell;
   Int32 i;
   for( i = 1; i < 4; i++ )
   {
      v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p0.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p0.y, 1.0f );
      v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p1.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p1.y, 1.0f );
      v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p2.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ dim ].triples[ 1 ].p2.y, 1.0f );
      surface->addVertex( &v1, (DWORD) 0 );
      surface->addVertex( &v2, (DWORD) 0 );
      surface->addVertex( &v3, (DWORD) 0 );
      surface->emitPoly();
      dim += quarter;
      if( dim >= HUD_RADAR_RING_COUNT )
         dim -= HUD_RADAR_RING_COUNT;
   }

   for( i = 0; i < 4; i++ )
   {
      Point2I upperL;
      upperL = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].bounds.upperL;
      Point2I lowerR;
      lowerR = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].ring.cornerPairs[ cell ].bounds.lowerR;
      upperL.x += offset.x;
      upperL.y += offset.y;
      lowerR.x += offset.x;
      lowerR.y += offset.y;
      surface->drawLine2d( &upperL, &lowerR, HUD_RADAR_GAUGE_DIM_COLOR );
      cell += quarter;
      if( cell >= HUD_RADAR_RING_COUNT )
         cell -= HUD_RADAR_RING_COUNT;
   }
}

//---------------------------------------------------------------------------------------------
// The percentage bar: one of the marker's 60 corner triangles, chosen by `value` (the fraction of
// the marker's travel) and drawn in palette entry 0xf8, then the bar's caption and the value as a percentage
// (clamped to 100) right-aligned against the control's text anchor.
//@WRITTEN 0x005189c8 SimGui::HudMtrRadar::renderPercentBar
void HudMtrRadar::renderPercentBar( GFXSurface *surface, Point2I offset, float value )
{
   // Never read: the original has three dead Point2F slots (six floats) here, below `travel` (left uninitialised; an
   // initialiser would add stores the original lacks).
   Point2F corner1, corner2, corner3;
   float travel = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.c7 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.c8 ) * value;
   float step = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.c7 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.c8 ) * HUD_RADAR_PERCENT_STEP;
   Int32 index = (Int32) ( travel / step );
   if( index >= HUD_RADAR_MARKER_COUNT )
      index = 0;
   surface->setFillColor( HUD_RADAR_SWEEP_COLOR );
   Point3F v1, v2, v3;
   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p0.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p0.y, 1.0f );
   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p1.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p1.y, 1.0f );
   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p2.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.corners[ index ].p2.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();

   Point2I at = offset;
   at += gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.labelAnchor;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &at, SimTagDictionary::getString( manager, IDSTR_ENERGY ) );

   value *= 100.0f;
   if( value > 99.9f )
      value = 100.0f;
   char text[ 200 ];
   sprintf( text, "%0.0f%%", value );
   at = offset;
   at += gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].marker.valueAnchor;
   at.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( text );
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &at, text );
}

//---------------------------------------------------------------------------------------------
// The linear gauge: `value` (-1 .. 1) mapped onto the needle's travel picks one of the 30 needle
// corner triangles, drawn in palette entry 0xf8.
//@WRITTEN 0x00518cc0 SimGui::HudMtrRadar::drawLinearGaugeBar
void HudMtrRadar::drawLinearGaugeBar( GFXSurface *surface, Point2I offset, float value )
{
   Point2F corner1, corner2, corner3;   // never read; see renderPercentBar
   float travel = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c4 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c3 ) * ( value + 1.0f ) * 0.5f;
   float step = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c4 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c3 ) * HUD_RADAR_LINEAR_STEP;
   Int32 index = (Int32) ( travel / step );
   if( index >= HUD_RADAR_NEEDLE_COUNT )
      index = 0;
   surface->setFillColor( HUD_RADAR_SWEEP_COLOR );
   Point3F v1, v2, v3;
   // The y sums are written table + offset.y: the int on the right goes through a register (loaded once) to fild, where
   // offset.x on the left is fild'ed from the parameter each time.
   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.y + offset.y, 1.0f );
   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.y + offset.y, 1.0f );
   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.y + offset.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();
}

//---------------------------------------------------------------------------------------------
// The pip: the angle (radians) as degrees wrapped into one turn, the 3-degree cell it falls in (cell 0 past 0x77), and that cell's pip triangle filled in palette entry `color`.
//@WRITTEN 0x00518e9c SimGui::HudMtrRadar::drawRotatedHudPip
void HudMtrRadar::drawRotatedHudPip( GFXSurface *surface, Int32 color, Point2I offset, float angle )
{
   float degrees = angle * HUD_RADAR_RADIANS_TO_DEGREES;
   while( degrees > HUD_RADAR_FULL_TURN )
      degrees -= HUD_RADAR_FULL_TURN;
   while( degrees < 0.0f )
      degrees += HUD_RADAR_FULL_TURN;
   Int32 cellDegrees = HUD_RADAR_GAUGE_CELL_DEGREES;
   Int32 cell = (Int32) ( degrees / cellDegrees );
   if( cell >= HUD_RADAR_RING_COUNT )
      cell = 0;
   surface->setFillColor( color );
   Point3F v1, v2, v3;
   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p0.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p0.y, 1.0f );
   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p1.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p1.y, 1.0f );
   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p2.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].pip.corners[ cell ].p2.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();
}

//---------------------------------------------------------------------------------------------
// The tick: as drawRotatedHudPip with the tick triangle of the cell, filled in palette entry `color`.
//@WRITTEN 0x00519028 SimGui::HudMtrRadar::renderRotatedIndicator
void HudMtrRadar::renderRotatedIndicator( GFXSurface *surface, Int32 color, Point2I offset, float angle )
{
   float degrees = angle * HUD_RADAR_RADIANS_TO_DEGREES;
   while( degrees > HUD_RADAR_FULL_TURN )
      degrees -= HUD_RADAR_FULL_TURN;
   while( degrees < 0.0f )
      degrees += HUD_RADAR_FULL_TURN;
   Int32 cellDegrees = HUD_RADAR_GAUGE_CELL_DEGREES;
   Int32 cell = (Int32) ( degrees / cellDegrees );
   if( cell >= HUD_RADAR_RING_COUNT )
      cell = 0;
   surface->setFillColor( color );
   Point3F v1, v2, v3;
   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p0.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p0.y, 1.0f );
   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p1.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p1.y, 1.0f );
   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p2.x, offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].tick.corners[ cell ].p2.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();
}

//---------------------------------------------------------------------------------------------
// A triangle: its three points rotated by `angle`, raised by half the frame's height cell, mapped through
// computeBitmapCenteredAnchor, moved by the control's offset and filled with the surface's current colour.
//@WRITTEN 0x005191b4 SimGui::HudMtrRadar::drawRotatedTriangle
void HudMtrRadar::drawRotatedTriangle( GFXSurface *surface, Point2F *first, Point2I offset, Point2F *second, Point2F *third, float angle )
{
   Point2F a, b, c;
   Point2I anchorA, anchorB, anchorC;
   float cosine = cos( angle );
   float sine = sin( angle );
   a.set( first->x * cosine + first->y * sine, -first->x * sine + first->y * cosine );
   b.set( second->x * cosine + second->y * sine, -second->x * sine + second->y * cosine );
   c.set( third->x * cosine + third->y * sine, -third->x * sine + third->y * cosine );
   Int32 half = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c2 >> 1;
   a.y += half;
   b.y += half;
   c.y += half;
   anchorA = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, a );
   anchorB = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, b );
   anchorC = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, c );
   Point3F v1, v2, v3;
   v1.set( anchorA.x + offset.x, anchorA.y + offset.y, 1.0f );
   v2.set( anchorB.x + offset.x, anchorB.y + offset.y, 1.0f );
   v3.set( anchorC.x + offset.x, anchorC.y + offset.y, 1.0f );
   surface->addVertex( &v1, (DWORD) 0 );
   surface->addVertex( &v2, (DWORD) 0 );
   surface->addVertex( &v3, (DWORD) 0 );
   surface->emitPoly();
}

//---------------------------------------------------------------------------------------------
// The contact's distance from the watched vehicle: a copy of the contact's position, the
// vehicle's position subtracted in place, the approximate length.
//@WRITTEN 0x00519488 SimGui::HudMtrRadar::distanceToTargetObject
float HudMtrRadar::distanceToTargetObject( Sensor::Blip *blip )
{
   return hudDistf( &blip->position, &m_watchedVehicle->transform.p );
}

//---------------------------------------------------------------------------------------------
// The contact's marker on the radar: its offset from the watched vehicle, in the radar's range units and
// rotated by the vehicle's heading, goes through computeBitmapCenteredAnchor and the control's offset to give the marker's
// pixel; the marker is a one- (high resolution) or no-pixel-wide square around it, one more pixel grown for the marked
// types, painted in the contact's team palette entry.  The colour is left as the stack held it for the codes 3, 5, 6 and 7
// (the original switch has no arm for them).
//@WRITTEN 0x005194e8 SimGui::HudMtrRadar::mapWorldOffsetToHudPixels
RectI HudMtrRadar::mapWorldOffsetToHudPixels( GFXSurface *surface, Sensor::Blip *blip, Point2I offset, float cosine, float sine )
{
   Point2F delta = *(Point2F *) &blip->position;
   const Point3F &position = m_watchedVehicle->transform.p;
   delta.x -= position.x;
   delta.y -= position.y;
   Point2F scaled( delta.x / m_range * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1,
                   delta.y / m_range * gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c1 );
   Point2F rotated( scaled.x * cosine + scaled.y * sine, -scaled.x * sine + scaled.y * cosine );
   rotated.y += gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c2 >> 1;
   Point2I anchor = computeBitmapCenteredAnchor( m_canvasMeetsMinimumResolution, rotated );
   anchor.x += offset.x;
   anchor.y += offset.y;
   Int32 thickness = m_canvasMeetsMinimumResolution == 1 ? 1 : 0;
   RectI box( anchor.x, anchor.y, anchor.x + thickness, anchor.y + thickness );
   bool unaffiliated = !( ( blip->objectFlags & HUD_BLIP_TYPE_VEHICLE_LIKE ) || ( blip->objectFlags & HUD_BLIP_TYPE_TURRET )
                          || ( blip->objectFlags & HUD_BLIP_TYPE_LARGE ) );
   Int32 team = unaffiliated ? 0 : blip->teamMask;
   Int32 color;
   switch( team )
   {
      case TeamMaskYellow:  color = HUD_TEAM_COLOR_FIRST;     break;
      case TeamMaskBlue:  color = HUD_TEAM_COLOR_FIRST + 1; break;
      case TeamMaskRed:  color = HUD_TEAM_COLOR_FIRST + 2; break;
      case TeamMaskPurple:  color = HUD_TEAM_COLOR_FIRST + 3; break;
      case 0:  color = HUD_TEAM_COLOR_NEUTRAL;   break;
   }
   if( blip->objectFlags & HUD_BLIP_TYPE_LARGE )
   {
      box.upperL.x -= thickness;
      box.upperL.y -= thickness;
      box.lowerR.x += thickness;
      box.lowerR.y += thickness;
   }
   surface->drawRect2d( &box, color );
   return box;
}

// Every contact within range is marked (the damaged ones flash, drawDamagedHudElement); the contact the vehicle
// tracks and the marker its order targets are boxed, grown by one pixel, in four lines.
//@WRITTEN 0x00519704 SimGui::HudMtrRadar::drawTargetHudOverlay
void HudMtrRadar::drawTargetHudOverlay( GFXSurface *surface, Point2I offset, float cosine, float sine )
{
   bool haveTracked = false;
   bool haveOrdered = false;
   RectI tracked, ordered;
   if( !m_contacts )
      return;
   SimObject *trackedTarget = m_watchedVehicle->trackedTarget;
   Int32 trackedId = trackedTarget ? trackedTarget->getId() : 0;
   ESNavMarker *orderTarget = m_watchedVehicle->refreshOrderTargetEntry();
   Int32 orderedId = orderTarget ? orderTarget->getId() : 0;
   Int32 i;
   for( i = m_contacts->size() - 1; i >= 0; i-- )
   {
      Sensor::Blip *blip = &(*m_contacts)[ i ];
      if( distanceToTargetObject( blip ) < m_range )
      {
         RectI box = mapWorldOffsetToHudPixels( surface, blip, offset, cosine, sine );
         if( blip->objectFlags & HUD_BLIP_TYPE_DAMAGED )
            drawDamagedHudElement( surface, blip, m_canvasMeetsMinimumResolution, box, manager->getCurrentTime() );
         if( blip->objectId == trackedId )
         {
            tracked = box;
            haveTracked = true;
         }
      }
   }
   for( i = 0; i < m_targets->size(); i++ )
   {
      Sensor::Blip *blip = &(*m_targets)[ i ];
      if( distanceToTargetObject( blip ) < m_range )
      {
         RectI box = mapWorldOffsetToHudPixels( surface, blip, offset, cosine, sine );
         if( blip->objectId == orderedId )
         {
            ordered = box;
            haveOrdered = true;
         }
      }
   }
   if( haveTracked )
   {
      Point2I from, to;
      tracked.upperL.x--;
      tracked.upperL.y--;
      tracked.lowerR.x++;
      tracked.lowerR.y++;
      from = tracked.upperL;
      to.set( from.x, tracked.lowerR.y );
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      to.x = from.x = tracked.lowerR.x;
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      from = tracked.upperL;
      to.set( tracked.lowerR.x, from.y );
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      to.y = from.y = tracked.lowerR.y;
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
   }
   if( haveOrdered )
   {
      Point2I from, to;
      ordered.upperL.x--;
      ordered.upperL.y--;
      ordered.lowerR.x++;
      ordered.lowerR.y++;
      from = ordered.upperL;
      to.set( from.x, ordered.lowerR.y );
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      to.x = from.x = ordered.lowerR.x;
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      from = ordered.upperL;
      to.set( ordered.lowerR.x, from.y );
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
      to.y = from.y = ordered.lowerR.y;
      surface->drawLine2d( &from, &to, HUD_TARGET_BRACKET_COLOR );
   }
}

//---------------------------------------------------------------------------------------------
// When the watched vehicle's team differs from the one the radar bitmaps were last painted for,
// every pixel of the resolution's first three bitmaps that carries one of the four team palette entries (0xf0..0xf3)
// or the neutral entry (0xf9) is repainted in the new team's entry, the texture is flushed, and the team is remembered.
//@WRITTEN 0x005199fc SimGui::HudMtrRadar::updateTeamColorIndex
void HudMtrRadar::updateTeamColorIndex( GFXSurface *surface )
{
   Int32 team = m_watchedVehicle->team;
   if( m_teamColorIndex != team )
   {
      Int32 color;
      switch( team )
      {
         case TeamMaskYellow:  color = HUD_TEAM_COLOR_FIRST;     break;
         case TeamMaskBlue:  color = HUD_TEAM_COLOR_FIRST + 1; break;
         case TeamMaskRed:  color = HUD_TEAM_COLOR_FIRST + 2; break;
         case TeamMaskPurple:  color = HUD_TEAM_COLOR_FIRST + 3; break;
         default: color = HUD_TEAM_COLOR_NEUTRAL;   break;
      }
      for( Int32 i = 0; i < HUD_TEAM_COLOR_BITMAP_COUNT; i++ )
      {
         Int32 size = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( i )->imageSize;
         BYTE *pixel = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( i )->pBits;
         BYTE *end = pixel + size;
         for( ; pixel != end; pixel++ )
         {
            BYTE entry = *pixel;
            if( ( entry >= HUD_TEAM_COLOR_FIRST && entry <= HUD_TEAM_COLOR_FIRST + 3 ) || entry == HUD_TEAM_COLOR_NEUTRAL )
               *pixel = color;
         }
         surface->flushTexture( m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( i ), true );
      }
      m_teamColorIndex = team;
   }
}

//---------------------------------------------------------------------------------------------
// slot 30.  The in-mission sensor radar.  The bitmap of the layout word's mode (the layout word 2 and 4 pick the
// second and third bitmap of the array) is drawn at the control's origin shifted by the frame's offset; while a highlight phase runs
// that is all (the on or off frame).  Otherwise the meter's outline, then, for a shown meter with a watched vehicle: the vehicle's
// heading, the translucent bitmap, and, with a working sensor, the rotating bezel, the caption (the sensor mode's tag and the range),
// the sweep needle, the contact markers, the bearing pips of the ordered and the tracked target (the tracked one coloured by the
// team of its object type) and, on the blink tick, a four-sample average of the vehicle's speed; then the speed text, the reactor
// level bar and the control axis' linear bar.
//@WRITTEN 0x00519b8c SimGui::HudMtrRadar::onRender
void HudMtrRadar::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   updateTeamColorIndex( surface );
   Point2I at( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c8,
               offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c9 );
   Int32 mode = 0;
   if( m_layoutSettings[ 0 ] == 2 )
      mode = 1;
   if( m_layoutSettings[ 0 ] == 4 )
      mode = 2;
   GFXBitmap *bitmap = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( mode );
   if( phaseTick() )
   {
      if( m_phaseMode == 1 )
         drawHighlightOnPhase( surface, at );
      else
         drawHighlightOffPhase( surface, at );
      return;
   }
   Parent::onRender( surface, offset, updateRect );
   if( !m_isShown || !m_watchedVehicle )
      return;
   refreshHud();
   float heading = computeHeadingFromVector( &m_watchedVehicle->transform );
   if( heading < 0.0f )
      heading += HUD_RADAR_HEADING_TURN;
   float cosine = cos( heading );
   float sine = sin( heading );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( HUD_RADAR_BITMAP_ALPHA );
   surface->drawBitmap2d( bitmap, &at, GFX_FLIP_NONE );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setFillMode( GFX_FILL_CONSTANT );
   if( m_watchedVehicle->sensorRecord.boundComponentId() && !m_watchedVehicle->sensorRecord.isDisabled() )
   {
      drawRotatedHudGauge( surface, at, heading );
      char caption[ 200 ];
      const char *label = SimTagDictionary::getString( manager, m_watchedVehicle->sensorRecord.getMode() == 0 ? IDSTR_RADAR_ACTIVE : IDSTR_RADAR_PASSIVE );
      sprintf( caption, HUD_RADAR_CAPTION_FORMAT, label, (double) m_range );
      Point2I captionAt = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.captionAnchor;
      captionAt.x += at.x;
      captionAt.y += at.y;
      captionAt.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( caption ) >> 1;
      surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &captionAt, caption );
      updateRotatedBitmapCorners( m_watchedVehicle->updateScopeRangeExtents(), m_watchedVehicle->getHeading() );
      drawThreeSegmentIndicator( surface, at );
      renderCenteredBitmap( surface, at );
      drawTargetHudOverlay( surface, at, cosine, sine );
      ESNavMarker *order = m_watchedVehicle->refreshOrderTargetEntry();
      if( order )
      {
         Point3F offsetToOrder = order->getTransform().p;
         offsetToOrder -= m_watchedVehicle->transform.p;
         // Stable build: a nav at an invalid location (not a finite float) gave atan2 an argument it faulted on;
         // memstar's ExeFixes.cpp:366-369 NOPs both zero tests so atan2 is never called. Here only that case is
         // skipped (bearing 0), a valid nav keeps its true bearing.
         const UInt32 xBits = *reinterpret_cast<const UInt32 *>( &offsetToOrder.x );
         const UInt32 yBits = *reinterpret_cast<const UInt32 *>( &offsetToOrder.y );
         const bool validOffset = ( xBits & 0x7F800000 ) != 0x7F800000 && ( yBits & 0x7F800000 ) != 0x7F800000;
         float bearing = ( !validOffset || ( offsetToOrder.x == 0.0f && offsetToOrder.y == 0.0f ) ) ? 0.0f
#line 1134
                         : m_atan( offsetToOrder.x, offsetToOrder.y );
         bearing = HUD_RADAR_QUARTER_TURN - bearing + heading;
         drawRotatedHudPip( surface, HUD_RADAR_ORDER_PIP_COLOR, at, bearing );
      }
      SimObject *target = m_watchedVehicle->trackedTarget;
      if( target )
      {
         Point2F toTarget = static_cast<SimCollideable *>( target )->getTransform().p;
         toTarget -= m_watchedVehicle->transform.p;
         float distance = m_hyp( toTarget.x, toTarget.y );
         // stable build: acos of a ratio that left [-1, 1] opened Borland's modal "acos: DOMAIN error"
         // box and froze a 192-AI City run here. The ratio is clamped to [-1, 1]; a non-finite position or
         // distance, or a zero distance, gives bearing 0 (as the nav-marker fix above does).
         float azimuth = 0.0f;
         if( m_isFiniteF( toTarget.x ) && m_isFiniteF( toTarget.y ) && m_isFiniteF( distance ) && distance > 0.0f
             && toTarget.x < distance )
            azimuth = m_acosSafe( toTarget.x / distance );
#line 1145
         if( toTarget.y < 0.0f )
            azimuth = HUD_RADAR_FULL_TURN_RADIANS - azimuth;
         azimuth -= HUD_RADAR_TRACK_OFFSET;
         Int32 team;
         switch( target->getType() & HUD_CONTACT_TYPE_MASK )
         {
            case HUD_CONTACT_TYPE_VEHICLE_B:
            case HUD_CONTACT_TYPE_VEHICLE_C:
            case HUD_CONTACT_TYPE_VEHICLE_D:
            case HUD_CONTACT_TYPE_VEHICLE_A:
               team = static_cast<Vehicle *>( target )->team;
               break;
            case HUD_CONTACT_TYPE_SHAPE:
               team = static_cast<StaticShape *>( target )->teamMask;
               break;
            case HUD_CONTACT_TYPE_INTERIOR:
               team = static_cast<StaticInterior *>( target )->team;
               break;
            default:
            {
               SSTargetQueryReply query;
               query.type = HUD_CONTACT_TARGET_QUERY;
               query.teamMask = 0;
               query.definitionBase = 0;
               query.displayText = 0;
               target->processQuery( &query );
               team = query.teamMask;
            }
         }
         Int32 teamColor;
         switch( team )
         {
            case TeamMaskYellow:  teamColor = HUD_TEAM_COLOR_FIRST;     break;
            case TeamMaskBlue:  teamColor = HUD_TEAM_COLOR_FIRST + 1; break;
            case TeamMaskRed:  teamColor = HUD_TEAM_COLOR_FIRST + 2; break;
            case TeamMaskPurple:  teamColor = HUD_TEAM_COLOR_FIRST + 3; break;
            case 0:  teamColor = HUD_TEAM_COLOR_NEUTRAL;   break;
         }
         Int32 color;
         if( gServerSettings.teamsEnabled )
            color = ( target->getType() & HUD_BLIP_TYPE_TEAMED ) ? teamColor : HUD_TEAM_COLOR_NEUTRAL;
         else if( target->getType() & HUD_BLIP_TYPE_VEHICLE_LIKE )
            color = HUD_RADAR_VEHICLE_PIP_COLOR;
         else if( target->getType() & HUD_BLIP_TYPE_TURRET )
            color = teamColor;
         else
            color = HUD_TEAM_COLOR_NEUTRAL;
         renderRotatedIndicator( surface, color, at, heading - azimuth );
      }
   }
   if( blinkTick() )
   {
      float speed = m_watchedVehicle->getSpeedScale() * ( m_watchedVehicle->forwardSpeed * HUD_RADAR_METERS_PER_SECOND_TO_KPH );
      m_speedReadout.samples[ m_speedReadout.sampleCount++ % HUD_RADAR_SPEED_SAMPLES ] = speed;
      sprintf( m_speedReadout.text, HUD_RADAR_SPEED_FORMAT,
               (double) ( ( m_speedReadout.samples[ 0 ] + m_speedReadout.samples[ 1 ] + m_speedReadout.samples[ 2 ] + m_speedReadout.samples[ 3 ] )
                          / ( m_speedReadout.sampleCount > HUD_RADAR_SPEED_SAMPLES ? HUD_RADAR_SPEED_SAMPLES : m_speedReadout.sampleCount ) ) );
   }
   Point2I speedAt = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.speedAnchor;
   speedAt.x += at.x;
   speedAt.y += at.y;
   speedAt.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( m_speedReadout.text ) >> 1;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &speedAt, m_speedReadout.text );
   surface->setFillMode( GFX_FILL_CONSTANT );
   float reactorLevel = m_watchedVehicle->reactorState.scaledComponentHits();
   renderPercentBar( surface, at, m_watchedVehicle->reactorState.levelFraction() * reactorLevel );
   surface->setFillMode( GFX_FILL_CONSTANT );
   drawLinearGaugeBar( surface, at, m_watchedVehicle->getThrottle() );

}

//---------------------------------------------------------------------------------------------
// slot 11.  HudMtrCtrl::inspectRead, then the current resolution's projection scale; the
// geometry tables are rebuilt from it.
//@WRITTEN 0x0051a584 SimGui::HudMtrRadar::inspectRead
void HudMtrRadar::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   inspector->read( IDITG_FONTNAME_TAG,
                    gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.projectionScale );
   gHudRadarTablesBuilt = false;
   buildAllHudGeometryTables();
}

//---------------------------------------------------------------------------------------------
// slot 12.  HudMtrCtrl::inspectWrite, then the current resolution's projection scale.
//@WRITTEN 0x0051a5d8 SimGui::HudMtrRadar::inspectWrite
void HudMtrRadar::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
   inspector->write( IDITG_FONTNAME_TAG,
                     gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.projectionScale );
}

// HudMtrCtrl::onAdd, then each resolution's bitmap array by tag with every bitmap flagged
// transparent, the two resource-set extents sized from bitmap 0 plus the table's margins, the current
// resolution and position re-applied, and the geometry tables built.
//@WRITTEN 0x0051a628 SimGui::HudMtrRadar::onAdd
bool HudMtrRadar::onAdd()
{
   Int32 i;
   if( !Parent::onAdd() )
      return false;
   m_bitmaps[ 0 ] = SimResource::loadByTag( manager, IDPBA_RADAR_LOW, true );
   for( i = 0; i < m_bitmaps[ 0 ]->numBitmaps; i++ )
      m_bitmaps[ 0 ]->getBitmap( i )->attribute |= BMA_TRANSPARENT;
   m_bitmaps[ 1 ] = SimResource::loadByTag( manager, IDPBA_RADAR_HIGH, true );
   for( i = 0; i < m_bitmaps[ 1 ]->numBitmaps; i++ )
      m_bitmaps[ 1 ]->getBitmap( i )->attribute |= BMA_TRANSPARENT;
   m_resourceSets[ 0 ].extent.set( (Int32) ( (float) ( m_bitmaps[ 0 ]->getBitmap( 0 )->width + gHudRadarGeometry[ 0 ].frame.c8 ) + gHudRadarGeometry[ 0 ].frame.c10 ),
                                   m_bitmaps[ 0 ]->getBitmap( 0 )->height + gHudRadarGeometry[ 0 ].frame.c9 );
   m_resourceSets[ 1 ].extent.set( (Int32) ( (float) ( m_bitmaps[ 1 ]->getBitmap( 0 )->width + gHudRadarGeometry[ 1 ].frame.c8 ) + gHudRadarGeometry[ 1 ].frame.c10 ),
                                   m_bitmaps[ 1 ]->getBitmap( 0 )->height + gHudRadarGeometry[ 1 ].frame.c9 );
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
   buildAllHudGeometryTables();
   return true;
}

// The base class's load, then any layout word other than 2 and 4 is 1.
//@WRITTEN 0x0051a8b0 SimGui::HudMtrRadar::loadLayoutSettings
void HudMtrRadar::loadLayoutSettings()
{
   Parent::loadLayoutSettings();
   if( m_layoutSettings[ 0 ] != 2 && m_layoutSettings[ 0 ] != 4 )
      m_layoutSettings[ 0 ] = 1;
}

// Modes 7 and 8 store the layout word and save; modes 0 and 1 store 1 and, like every other
// mode, go on to the base class's.
//@WRITTEN 0x0051a8d8 SimGui::HudMtrRadar::setHudDisplayMode
void HudMtrRadar::setHudDisplayMode( Int32 mode )
{
   switch( mode )
   {
      case OptionInnerBackground:
         m_layoutSettings[ 0 ] = 2;
         saveLayoutSettings();
         return;
      case OptionSolidBackground:
         m_layoutSettings[ 0 ] = 4;
         saveLayoutSettings();
         return;
      case OptionOn:
         m_layoutSettings[ 0 ] = 1;
         break;
      case OptionOff:
         m_layoutSettings[ 0 ] = 1;
         break;
   }
   Parent::setHudDisplayMode( mode );
}

// 1 while the meter is hidden; shown, layout word 2 reads as mode 8, 4 as mode 7, anything else 0.
//@WRITTEN 0x0051a92c SimGui::HudMtrRadar::getHudDisplayMode
Int32 HudMtrRadar::getHudDisplayMode()
{
   if( isHudShown() )
   {
      if( m_layoutSettings[ 0 ] == 2 )
         return OptionInnerBackground;
      if( m_layoutSettings[ 0 ] == 4 )
         return OptionSolidBackground;
      return 0;
   }
   return 1;
}

//---------------------------------------------------------------------------------------------
// The box is grown by two pixels each way; the brackets' colour is the palette entry
// 0xf0 plus the contact's two state bits (blip flags 27..28).  High resolution (index 1) steps through five
// phases of ten-pixel-per-second... (time * 20) mod 5, each drawing four short two-pixel dashes at the
// corners, so the bracket appears to crawl around the box; low resolution alternates (time * 10) mod 2
// between the top/left pair of edges and the bottom/right pair.
//@WRITTEN 0x0051a968 SimGui::drawDamagedHudElement
void drawDamagedHudElement( GFXSurface *surface, Sensor::Blip *blip, Int32 resolution, RectI box, float time )
{
   box.upperL.x -= SS_HUD_DAMAGED_BOX_GROW;
   box.upperL.y -= SS_HUD_DAMAGED_BOX_GROW;
   box.lowerR.x += SS_HUD_DAMAGED_BOX_GROW;
   box.lowerR.y += SS_HUD_DAMAGED_BOX_GROW;
   DWORD color = ( ( blip->objectFlags >> SS_HUD_DAMAGED_STATE_SHIFT ) & SS_HUD_DAMAGED_STATE_MASK ) + SS_HUD_DAMAGED_FIRST_COLOR;

   if( resolution == 1 )
   {
      Int32 phase = (Int32) ( time * SS_HUD_DAMAGED_HIGH_RES_RATE ) % SS_HUD_DAMAGED_PHASES;
      switch( phase )
      {
         case 0:
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y ), &Point2I( box.upperL.x + 1, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.upperL.x + 2, box.upperL.y ), &Point2I( box.upperL.x + 3, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x, box.lowerR.y ), &Point2I( box.lowerR.x - 1, box.lowerR.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x - 3, box.lowerR.y ), &Point2I( box.lowerR.x - 2, box.lowerR.y ), color );
            break;
         case 1:
            surface->drawLine2d( &Point2I( box.upperL.x + 2, box.upperL.y ), &Point2I( box.upperL.x + 3, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.upperL.x + 4, box.upperL.y ), &Point2I( box.upperL.x + 5, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x - 3, box.lowerR.y ), &Point2I( box.lowerR.x - 2, box.lowerR.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x - 5, box.lowerR.y ), &Point2I( box.lowerR.x - 4, box.lowerR.y ), color );
            break;
         case 2:
            surface->drawLine2d( &Point2I( box.upperL.x + 4, box.upperL.y ), &Point2I( box.upperL.x + 5, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x, box.lowerR.y - 4 ), &Point2I( box.lowerR.x, box.lowerR.y - 3 ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x - 5, box.lowerR.y ), &Point2I( box.lowerR.x - 4, box.lowerR.y ), color );
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y + 3 ), &Point2I( box.upperL.x, box.upperL.y + 4 ), color );
            break;
         case 3:
            surface->drawLine2d( &Point2I( box.lowerR.x, box.lowerR.y - 4 ), &Point2I( box.lowerR.x, box.lowerR.y - 3 ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x, box.lowerR.y - 2 ), &Point2I( box.lowerR.x, box.lowerR.y - 1 ), color );
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y + 3 ), &Point2I( box.upperL.x, box.upperL.y + 4 ), color );
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y + 1 ), &Point2I( box.upperL.x, box.upperL.y + 2 ), color );
            break;
         case 4:
            surface->drawLine2d( &Point2I( box.lowerR.x, box.lowerR.y - 2 ), &Point2I( box.lowerR.x, box.lowerR.y - 1 ), color );
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y ), &Point2I( box.upperL.x + 1, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y + 1 ), &Point2I( box.upperL.x, box.upperL.y + 2 ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x - 3, box.lowerR.y ), &Point2I( box.lowerR.x - 2, box.lowerR.y ), color );
            break;
      }
   }
   else
   {
      Int32 phase = (Int32) ( time * SS_HUD_DAMAGED_LOW_RES_RATE ) % SS_HUD_DAMAGED_LOW_RES_PHASES;
      switch( phase )
      {
         case 0:
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y ), &Point2I( box.lowerR.x - 1, box.upperL.y ), color );
            surface->drawLine2d( &Point2I( box.upperL.x + 1, box.lowerR.y ), &Point2I( box.lowerR.x, box.lowerR.y ), color );
            break;
         case 1:
            surface->drawLine2d( &Point2I( box.upperL.x, box.upperL.y + 1 ), &Point2I( box.upperL.x, box.lowerR.y ), color );
            surface->drawLine2d( &Point2I( box.lowerR.x, box.upperL.y ), &Point2I( box.lowerR.x, box.lowerR.y - 1 ), color );
            break;
      }
   }
}

}  // namespace SimGui
