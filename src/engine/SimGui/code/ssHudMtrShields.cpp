#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudControls.h>
#include <g_surfac.h>
#include <ssVehicleClass.h>


static inline UInt8 modulatorQueued( SSShieldAttachment *attachment )
{
   return attachment->damageEntry ? attachment->damageEntry->queued : 0;
}

static inline bool modulatorOperational( SSShieldRecord *record )
{
   return record->shieldModulator.typeRow && !modulatorQueued( &record->shieldModulator );
}

namespace SimGui
{

enum { HUD_SHIELDS_CAPTION_TAG = IDSTR_SHIELDS, HUD_SHIELDS_CORNER_COUNT = 60 };

// Set by buildGaugeGeometry.
bool gHudShieldsGeometryBuilt = 0;

// Compared against a cell's value when the scan-line is filled.
static Int32 gHudShieldsMarkerCell = 0;

class HudShieldsCornerTriple { public: Point2F p0, p1, p2; HudShieldsCornerTriple() {} };
struct HudShieldsGeometry
{
   // These names describe the uses seen in the helpers, not recovered original member names.
   Int32 sweepRadius, centerSpan, anchorYOffset;
   float projectionDepth;
   struct Gauge
   {
      Int32 needleBaseRadius, needleLength, needleWidth;
      Point2I caption, percent;
      float startAngle, endAngle;
      HudShieldsCornerTriple corners[ HUD_SHIELDS_CORNER_COUNT ];
   } gauge;
   struct Label
   {
      Int32 radius;
      Point2I overlay;
      Int32 verticalInset;
   } label;
};

HudShieldsGeometry gHudShieldsGeometry[ 2 ];
static float gHudShieldSweepAngle = 0.0f;

//@WRITTEN 0x0051b668 SimGui::HudMtrShields::HudMtrShields
HudMtrShields::HudMtrShields()
{
   m_options.push_back( (OptionType) 9 );
   m_shieldsCaption = 0;
   m_geometryDirty = true;
   m_indicatorCenter.set( 0, 0 );
   m_indicatorEndpoint.set( 0, 0 );
   m_leftLabelAnchor.set( 0, 0 );
   m_rightLabelAnchor.set( 0, 0 );
   m_leftIndicatorText[ 0 ] = 0;
   m_rightIndicatorText[ 0 ] = 0;
   m_resourceSets[ 0 ].firstBitmapTag = IDBMP_SHIELDS_LOW;
   m_resourceSets[ 0 ].secondBitmapTag = IDBMP_STR_CIRCLE_LOW;
   m_resourceSets[ 0 ].thirdBitmapTag = IDBMP_SHIELDS_LOW_SOLID;
   m_resourceSets[ 0 ].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[ 1 ].firstBitmapTag = IDBMP_SHIELDS;
   m_resourceSets[ 1 ].secondBitmapTag = IDBMP_STR_CIRCLE;
   m_resourceSets[ 1 ].thirdBitmapTag = IDBMP_SHIELDS_SOLID;
   m_resourceSets[ 1 ].fontTag = IDFNT_HUD_HIGH_RES;
   m_lastShieldFraction = 10.0f;
   m_lastShieldAngle = 10.0f;
   m_lastShieldWeight = 10.0f;
   if( !gHudShieldsGeometryBuilt )
   {
      gHudShieldsGeometry[ 0 ].sweepRadius = 0x1b; gHudShieldsGeometry[ 0 ].centerSpan = 0x4a; gHudShieldsGeometry[ 0 ].anchorYOffset = -7; gHudShieldsGeometry[ 0 ].projectionDepth = 150.0f;
      gHudShieldsGeometry[ 0 ].gauge.needleBaseRadius = 0x20; gHudShieldsGeometry[ 0 ].gauge.needleLength = 0xc; gHudShieldsGeometry[ 0 ].gauge.needleWidth = 4; gHudShieldsGeometry[ 0 ].gauge.caption.x = 0x18;
      gHudShieldsGeometry[ 0 ].gauge.caption.y = 0x26; gHudShieldsGeometry[ 0 ].gauge.percent.x = 0x2e; gHudShieldsGeometry[ 0 ].gauge.percent.y = 0x2d; gHudShieldsGeometry[ 0 ].gauge.startAngle = 3.6f; gHudShieldsGeometry[ 0 ].gauge.endAngle = 6.15f;
      gHudShieldsGeometry[ 0 ].label.radius = 0x10; gHudShieldsGeometry[ 0 ].label.overlay.x = 6; gHudShieldsGeometry[ 0 ].label.overlay.y = 7; gHudShieldsGeometry[ 0 ].label.verticalInset = 2;
      gHudShieldsGeometry[ 1 ].sweepRadius = 0x37; gHudShieldsGeometry[ 1 ].centerSpan = 0x94; gHudShieldsGeometry[ 1 ].anchorYOffset = -14; gHudShieldsGeometry[ 1 ].projectionDepth = 300.0f;
      gHudShieldsGeometry[ 1 ].gauge.needleBaseRadius = 0x3d; gHudShieldsGeometry[ 1 ].gauge.needleLength = 0x19; gHudShieldsGeometry[ 1 ].gauge.needleWidth = 8; gHudShieldsGeometry[ 1 ].gauge.caption.x = 0x30;
      gHudShieldsGeometry[ 1 ].gauge.caption.y = 0x4c; gHudShieldsGeometry[ 1 ].gauge.percent.x = 0x4e; gHudShieldsGeometry[ 1 ].gauge.percent.y = 0x57; gHudShieldsGeometry[ 1 ].gauge.startAngle = 3.6f; gHudShieldsGeometry[ 1 ].gauge.endAngle = 6.15f;
      gHudShieldsGeometry[ 1 ].label.radius = 0x20; gHudShieldsGeometry[ 1 ].label.overlay.x = 0xc; gHudShieldsGeometry[ 1 ].label.overlay.y = 0xe; gHudShieldsGeometry[ 1 ].label.verticalInset = 4;
   }
}

//@WRITTEN 0x0051b8f0 SimGui::HudMtrShields::computeCenteredAnchor
Point2I HudMtrShields::computeCenteredAnchor( Int32 resolution, Point2F point )
{
   float y = (float)( point.y * 0.707106781 );
   Point3F view( point.x, y, y + gHudShieldsGeometry[ resolution ].projectionDepth );
   Point2I anchor;
   anchor.x = (Int32)( view.x / view.z * gHudShieldsGeometry[ resolution ].projectionDepth );
   anchor.y = (Int32)( view.y / view.z * gHudShieldsGeometry[ resolution ].projectionDepth );
   anchor.x += gHudShieldsGeometry[ resolution ].centerSpan >> 1;
   anchor.y = m_resourceSets[ resolution ].firstBitmap->height - anchor.y + gHudShieldsGeometry[ resolution ].anchorYOffset;
   return anchor;
}

// Mode 9 stores layout word 2 and saves; any other mode clears the word and is the base class's.
//@WRITTEN 0x0051b9d0 SimGui::HudMtrShields::setHudDisplayMode
void HudMtrShields::setHudDisplayMode( Int32 mode )
{
   m_geometryDirty = true;
   switch( mode )
   {
      case OptionBackground:
         m_layoutSettings[ 0 ] = 2;
         saveLayoutSettings();
         break;
      default:
         m_layoutSettings[ 0 ] = 0;
         Parent::setHudDisplayMode( mode );
         break;
   }
}

// Returns mode 9 when the first setting is 2, else the base display mode.
//@WRITTEN 0x0051ba00 SimGui::HudMtrShields::getHudDisplayMode
Int32 HudMtrShields::getHudDisplayMode()
{
   return m_layoutSettings[ 0 ] == 2 ? OptionBackground : Parent::getHudDisplayMode();
}

//@WRITTEN 0x0051ba1c SimGui::HudMtrShields::rotateGaugeCorners
void HudMtrShields::rotateGaugeCorners( HudShieldsCornerTriple *out, const Point2F *first,
   const Point2F *second, const Point2F *third, float angle, Int32 resolution )
{
   Point2F p0, p1, p2;
   Point2I a, b, c;
   float cosine = (float)cos( angle );
   float sine = (float)sin( angle );
   p0.set( first->x * cosine + first->y * sine, -first->x * sine + first->y * cosine );
   p1.set( second->x * cosine + second->y * sine, -second->x * sine + second->y * cosine );
   p2.set( third->x * cosine + third->y * sine, -third->x * sine + third->y * cosine );
   Int32 halfSpan = gHudShieldsGeometry[ resolution ].centerSpan >> 1;
   p0.y += halfSpan;
   p1.y += halfSpan;
   p2.y += halfSpan;
   a = computeCenteredAnchor( resolution, p0 );
   b = computeCenteredAnchor( resolution, p1 );
   c = computeCenteredAnchor( resolution, p2 );
   out->p0.set( (float)a.x, (float)a.y );
   out->p1.set( (float)b.x, (float)b.y );
   out->p2.set( (float)c.x, (float)c.y );
}

//@WRITTEN 0x0051bc18 SimGui::HudMtrShields::buildGaugeGeometry
void HudMtrShields::buildGaugeGeometry()
{
   Point2F first;
   Point2F second;
   Point2F third;
   float span;
   float step;
   float angle;
   if( !gHudShieldsGeometryBuilt )
   {
      gHudShieldsGeometryBuilt = true;
      for( Int32 resolution = 0; resolution < 2; resolution++ )
      {
         span = gHudShieldsGeometry[ resolution ].gauge.endAngle - gHudShieldsGeometry[ resolution ].gauge.startAngle;
         step = (float)( span * ( 1.0L / 59.0L ) );
         angle = gHudShieldsGeometry[ resolution ].gauge.startAngle;
         first.set( 0.0f, (float)( gHudShieldsGeometry[ resolution ].gauge.needleBaseRadius + gHudShieldsGeometry[ resolution ].gauge.needleLength ) );
         second.set( (float)( gHudShieldsGeometry[ resolution ].gauge.needleWidth >> 1 ), (float)gHudShieldsGeometry[ resolution ].gauge.needleBaseRadius );
         third.set( -second.x, second.y );
         for( Int32 i = 0; i < HUD_SHIELDS_CORNER_COUNT; i++, angle += step )
            rotateGaugeCorners( &gHudShieldsGeometry[ resolution ].gauge.corners[ i ], &first, &second, &third, angle, resolution );
      }
   }
}

//@WRITTEN 0x0051bd3c SimGui::HudMtrShields::drawIconByDisplayMode
void HudMtrShields::drawIconByDisplayMode( GFXSurface *surface, Point2I position )
{
   switch( m_phaseIndex ) {
   case PhaseStage1A:
   case PhaseStage1B: {
      Point2I p( position.x + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() >> 1 ),
                 position.y + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1 ) );
      surface->drawPoint2d( &p, SS_HUD_CLOSE_BOX_COLOR_IDLE );
      break;
   }
   case PhaseStage2A:
   case PhaseStage2B: {
      Point2I p( position.x + 20,
                 position.y + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1 ) );
      Point2I q( position.x + m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20, p.y );
      surface->drawLine2d( &p, &q, SS_HUD_CLOSE_BOX_COLOR_IDLE );
      break;
   }
   case PhaseStage3A:
   case PhaseStage3B: {
      Point2I p( position.x + 10, position.y + 20 );
      Point2I size( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20,
                    m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() - 40 );
      surface->drawBitmap2d( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap, &p, &size );
   }
   case PhaseEnd:
      if( m_phaseIndex == PhaseStage3B ) m_phaseMode = 0;
   }
}

//@WRITTEN 0x0051bea0 SimGui::HudMtrShields::drawCenteredIconWithMargin
void HudMtrShields::drawCenteredIconWithMargin( GFXSurface *surface, Point2I position )
{
   switch( m_phaseIndex ) {
   case PhaseStage1A:
   case PhaseStage1B: {
      Point2I p( position.x + 10, position.y + 20 );
      Point2I size( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20,
                    m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() - 40 );
      surface->drawBitmap2d( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap, &p, &size );
      break;
   }
   case PhaseStage2A:
   case PhaseStage2B: {
      Point2I p( position.x + 20,
                 position.y + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1 ) );
      Point2I q( position.x + m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() - 20, p.y );
      surface->drawLine2d( &p, &q, SS_HUD_CLOSE_BOX_COLOR_IDLE );
      break;
   }
   case PhaseStage3A:
   case PhaseStage3B: {
      Point2I p( position.x + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getWidth() >> 1 ),
                 position.y + ( m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap->getHeight() >> 1 ) );
      surface->drawPoint2d( &p, SS_HUD_CLOSE_BOX_COLOR_IDLE );
      break;
   }
   case PhaseEnd:
      m_phaseMode = 0;
      setVisible( false );
   }
}

//@WRITTEN 0x0051c008 SimGui::HudMtrShields::renderPercentGauge
void HudMtrShields::renderPercentGauge( GFXSurface *surface, Point2I position, float fraction )
{
   // Never read: the original has three dead Point2F slots (six floats) here, above `travel`, as HudMtrRadar::renderPercentBar does.
   Point2F corner1, corner2, corner3;
   if( fraction > 0.949f ) fraction = 1.0f;
   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setFillMode( GFX_FILL_CONSTANT );
   float travel = ( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.endAngle -
                    gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.startAngle ) * fraction;
   float step = (float)( ( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.endAngle -
                           gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.startAngle ) * ( 1.0L / 59.0L ) );
   Int32 index = (Int32)( travel / step );
   if( index >= HUD_SHIELDS_CORNER_COUNT ) index = HUD_SHIELDS_CORNER_COUNT;
   surface->setFillColor( 0xf8 );
   HudShieldsCornerTriple &corner = gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.corners[ index ];
   Point3F p0( position.x + corner.p0.x, position.y + corner.p0.y, 1.0f );
   Point3F p1( position.x + corner.p1.x, position.y + corner.p1.y, 1.0f );
   Point3F p2( position.x + corner.p2.x, position.y + corner.p2.y, 1.0f );
   surface->addVertex( &p0, (DWORD)0 );
   surface->addVertex( &p1, (DWORD)0 );
   surface->addVertex( &p2, (DWORD)0 );
   surface->emitPoly();
   Point2I at = position;
   at += gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.caption;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &at, m_shieldsCaption );
   char text[ 200 ];
   sprintf( text, "%0.0f%%", fraction * 100.0f );
   at = position;
   at += gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].gauge.percent;
   at.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( text );
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &at, text );
}

// (nothing in the image calls it).  Repaints the overlay bitmap's cells: every set pixel of the second bitmap is
// copied into the first, at the geometry's overlay offset, as colour 0xf7 when it holds the marker cell and 0xf5 otherwise; the marker
// then steps on (0..0x30) and the texture cache is flushed.
//@ 0x0051c2d8
void HudMtrShields::updateOverlayBitmap( GFXSurface *surface )
{
   GFXBitmap *dest = m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap;
   GFXBitmap *source = m_resourceSets[ m_canvasMeetsMinimumResolution ].secondBitmap;
   BYTE *dst = dest->pBits;
   BYTE *src = source->pBits;
   Int32 sourceSkip = source->stride - source->width;
   dst += dest->stride * gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.overlay.y
        + gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.overlay.x;
   Int32 y, x;
   for( y = 0; y < source->height; y++ )
   {
      BYTE *row = dst;
      for( x = 0; x < source->width; x++, row++, src++ )
      {
         if( !*src )
            continue;
         if( *src == gHudShieldsMarkerCell )
            *row = 0xf7;
         else
            *row = 0xf5;
      }
      src += sourceSkip;
      dst += dest->stride;
   }
   gHudShieldsMarkerCell++;
   if( gHudShieldsMarkerCell > 0x30 )
      gHudShieldsMarkerCell = 0;
   surface->flushTextureCache();
}

//@WRITTEN 0x0051c3e8 SimGui::HudMtrShields::drawSweepingScanLine
void HudMtrShields::drawSweepingScanLine( GFXSurface *surface, Point2I position )
{
   Point2F center;
   float halfHeight;
   Point2F endpoint;
   halfHeight = (float)( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].centerSpan >> 1 );
   center.x = 0.0f;
   center.y = halfHeight;
   gHudShieldSweepAngle -= 0.1f;
   endpoint.x = (float)( -sin( gHudShieldSweepAngle ) * gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].sweepRadius );
   endpoint.y = (float)( cos( gHudShieldSweepAngle ) * gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].sweepRadius );
   endpoint.x += center.x;
   endpoint.y += center.y;
   Point2I a = computeCenteredAnchor( m_canvasMeetsMinimumResolution, endpoint );
   Point2I b = computeCenteredAnchor( m_canvasMeetsMinimumResolution, center );
   a.x += position.x; a.y += position.y;
   b.x += position.x; b.y += position.y;
   surface->drawLine2d( &a, &b, 0xf8 );
}

//@WRITTEN 0x0051c520 roundHudShieldHalfUp
static double __stdcall roundHudShieldHalfUp( float value )
{
   if( floor( value ) + 0.5f > value )
      return floor( value );
   return ceil( value );
}

//@WRITTEN 0x0051c570 SimGui::HudMtrShields::selectCompassSprite
void HudMtrShields::selectCompassSprite( float weight, float angle )
{
   m_geometryDirty = false;
   Int32 heading = (Int32)roundHudShieldHalfUp( angle * 7.63943f ) + 1;
   while( heading > 48 ) heading -= 48;
   while( heading < 1 ) heading += 48;
   Int32 inner = (Int32)( weight * 8.0f );
   Int32 outer = 24 - ( weight > 0.5f ? (Int32)( ( weight - 0.5f ) * 8.0f ) : 0 );
   Int32 middle = ( ( outer - inner ) >> 1 ) + inner;
   GFXBitmap *target = ( m_layoutSettings[ 0 ] & 2 ) ? m_resourceSets[ m_canvasMeetsMinimumResolution ].thirdBitmap : m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap;
   GFXBitmap *source = m_resourceSets[ m_canvasMeetsMinimumResolution ].secondBitmap;
   UInt8 *dst = target->pBits;
   UInt8 *src = source->pBits;
   Int32 sourceRemainder = source->stride - source->width;
   dst += target->stride * gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.overlay.y + gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.overlay.x;
   if( m_watchedVehicle->shieldRecord.fraction() == 0.0f )
      for( Int32 i = 0; i <= 48; i++ ) m_paletteMap[ i ] = 0xf7;
   else if( weight == 0.0f )
      for( Int32 i = 0; i <= 48; i++ ) m_paletteMap[ i ] = 0xf4;
   else {
      for( Int32 i = 0; i <= 48; i++ ) {
         Int32 sector = i - heading + 1;
         if( sector < 1 ) sector += 48;
         if( sector <= inner || sector > 48 - inner ) m_paletteMap[ i ] = 0xf6;
         else if( sector > outer && sector <= 48 - outer ) m_paletteMap[ i ] = 0xf7;
         else if( sector <= middle || sector > 48 - middle ) m_paletteMap[ i ] = 0xf5;
         else m_paletteMap[ i ] = 0xf4;
      }
   }
   for( Int32 y = 0; y < source->height; y++ ) {
      UInt8 *pixel = dst;
      for( Int32 x = 0; x < source->width; x++, pixel++, src++ )
         if( *src ) *pixel = m_paletteMap[ *src ];
      src += sourceRemainder;
      dst += target->stride;
   }
}

//@WRITTEN 0x0051c800 SimGui::HudMtrShields::updateIndicatorLabels
void HudMtrShields::updateIndicatorLabels( float weight, float angle )
{
   while( angle < 0.0f ) angle += 6.2831855f;
   while( angle > 6.283185307179586 ) angle -= 6.2831855f;
   float cosine = (float)cos( angle );
   float sine = (float)sin( angle );
   Point2F center( 0.0f, (float)( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].centerSpan >> 1 ) );
   Point2F endpoint( (float)( -gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].sweepRadius * sine ),
                     (float)( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].sweepRadius * cosine ) + center.y );
   m_indicatorCenter = computeCenteredAnchor( m_canvasMeetsMinimumResolution, center );
   m_indicatorEndpoint = computeCenteredAnchor( m_canvasMeetsMinimumResolution, endpoint );
   // The font is reached through the resource's own operator->: the original body has no null test.
   Int32 radius = gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.radius - ( m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( "70" ) >> 1 );
   Point2F labelOffset( (float)( -radius * sine ), (float)( radius * cosine ) );
   sprintf( m_leftIndicatorText, "%0.0f", 49.0f * weight + 50.0f );
   Point2F labelPoint;
   labelPoint.set( labelOffset.x, (float)( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].centerSpan >> 1 ) + labelOffset.y );
   m_leftLabelAnchor = computeCenteredAnchor( m_canvasMeetsMinimumResolution, labelPoint );
   m_leftLabelAnchor.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( m_leftIndicatorText ) >> 1;
   m_leftLabelAnchor.y -= ( m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getHeight() >> 1 ) + gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.verticalInset;
   sprintf( m_rightIndicatorText, "%0.0f", 50.0f - 49.0f * weight );
   labelPoint.set( -labelOffset.x, -labelOffset.y + (float)( gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].centerSpan >> 1 ) );
   m_rightLabelAnchor = computeCenteredAnchor( m_canvasMeetsMinimumResolution, labelPoint );
   m_rightLabelAnchor.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( m_rightIndicatorText ) >> 1;
   m_rightLabelAnchor.y -= ( m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getHeight() >> 1 ) + gHudShieldsGeometry[ m_canvasMeetsMinimumResolution ].label.verticalInset;
}

//@WRITTEN 0x0051cb9c SimGui::HudMtrShields::drawTwoSegmentIndicator
void HudMtrShields::drawTwoSegmentIndicator( GFXSurface *surface, Point2I position )
{
   Point2I first, second;
   first = m_indicatorCenter;
   first += position;
   second = m_indicatorEndpoint;
   second += position;
   surface->drawLine2d( &first, &second, SS_HUD_CLOSE_BOX_COLOR_IDLE );
   first = m_leftLabelAnchor;
   first += position;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &first, m_leftIndicatorText );
   second = m_rightLabelAnchor;
   second += position;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &second, m_rightIndicatorText );
}

//@WRITTEN 0x0051cca4 SimGui::HudMtrShields::setCanvasMeetsMinimumResolution
void HudMtrShields::setCanvasMeetsMinimumResolution( Int32 ok )
{
   m_geometryDirty = true;
   Parent::setCanvasMeetsMinimumResolution( ok );
}

//@WRITTEN 0x0051ccb4 SimGui::HudMtrShields::onRender
void HudMtrShields::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   if( phaseTick() ) {
      if( m_phaseMode == 1 ) drawIconByDisplayMode( surface, offset );
      else drawCenteredIconWithMargin( surface, offset );
      return;
   }
   Parent::onRender( surface, offset, updateRect );
   if( !m_isShown || !m_watchedVehicle ) return;
   float weight = m_watchedVehicle->shieldRecord.getCurrentWeight();
   float angle = m_watchedVehicle->shieldRecord.getReducedAngle();
   float fraction = m_watchedVehicle->shieldRecord.fraction();
   m_geometryDirty |= !( IsEqual( weight, m_lastShieldWeight ) && IsEqual( angle, m_lastShieldAngle ) );
   m_geometryDirty |= fraction != m_lastShieldFraction && ( fraction == 0.0f || m_lastShieldFraction == 0.0f );
   m_lastShieldWeight = weight;
   m_lastShieldAngle = angle;
   m_lastShieldFraction = fraction;
   GFXBitmap *bitmap = ( m_layoutSettings[ 0 ] & 2 ) ?
      m_resourceSets[ m_canvasMeetsMinimumResolution ].thirdBitmap :
      m_resourceSets[ m_canvasMeetsMinimumResolution ].firstBitmap;
   if( m_geometryDirty ) {
      selectCompassSprite( weight, angle );
      updateIndicatorLabels( weight, angle );
      GFXBitmap *texture = bitmap;
      surface->setTextureMap( texture );
      surface->flushTexture( texture, true );
      surface->setTextureMap( texture );
   }
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( 0.7f );
   surface->drawBitmap2d( bitmap, &offset );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   if( modulatorOperational( &m_watchedVehicle->shieldRecord ) )
      drawTwoSegmentIndicator( surface, offset );
   renderPercentGauge( surface, offset, fraction );
}

//@WRITTEN 0x0051cf9c SimGui::HudMtrShields::inspectRead
void HudMtrShields::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   gHudShieldsGeometryBuilt = false;
   buildGaugeGeometry();
   m_geometryDirty = true;
}

//@WRITTEN 0x0051cfc0 SimGui::HudMtrShields::inspectWrite
void HudMtrShields::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
}

//@WRITTEN 0x0051cfc8 SimGui::HudMtrShields::onAdd
bool HudMtrShields::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_shieldsCaption = SimTagDictionary::getString( manager, HUD_SHIELDS_CAPTION_TAG );
   m_resourceSets[ 0 ].extent.set( m_resourceSets[ 0 ].firstBitmap->width,
                                   m_resourceSets[ 0 ].firstBitmap->height + 3 );
   m_resourceSets[ 1 ].extent.set( m_resourceSets[ 1 ].firstBitmap->width,
                                   m_resourceSets[ 1 ].firstBitmap->height );
   buildGaugeGeometry();
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
   return true;
}

}  // namespace SimGui
