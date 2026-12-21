//
// ssHudMtrAimReticle.cpp -- SimGui::HudMtrAimReticle.  Layout and
// evidence: SimGui/inc/ssHudMtrAimReticle.h.
//
// The constructor, overrides and rendering helpers are transcribed below; runtime parity remains unmeasured.
//
// The original getTOS expansion in projectHudIndicator is the earlier revision of the inline (the flag address kept in its
// own local, as in simTed.cpp), so this TU selects it.
#define SS_TS_CAMERA_GETTOS_REV1
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudMtrAimReticle.h>
#include <ssHudManager.h>
#include <simResource.h>
#include <weaponArray.h>
#include <ssHercQuery.h>
#include <esNavMarker.h>
#include <netPacketStream.h>
#include <ssProjectileDefinitionStore.h>
#include <PlayerManager.h>
#include <ssTeamRelation.h>
#include <grdFile.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 25


// loadHudElementResource's bitmap counts: the first array holds two bitmaps, the second three.
#define HUD_RETICLE_FIRST_ARRAY_BITMAPS    2
#define HUD_RETICLE_SECOND_ARRAY_BITMAPS   3

#define HUD_RETICLE_TYPE_VEHICLE_LIKE  0x00000200

// onRender's constants.
#define HUD_RETICLE_BITMAP_ALPHA   0.7f
#define HUD_RETICLE_TARGET_QUERY   0x495
#define HUD_RETICLE_TARGET_MODE    2
#define HUD_RETICLE_NEAR_PIXELS    12
#define HUD_RETICLE_BITMAP_NEAR    1
#define HUD_RETICLE_BITMAP_READY   2

// drawHudElementForMode's team palette: the same run the radar and the damaged-contact brackets use (0xf0..0xf3, neutral 0xf9).
// projectHudIndicator's constants.
#define HUD_INDICATOR_COLOR          0xf8
#define HUD_INDICATOR_FORWARD_ROW    1
#define HUD_INDICATOR_RADIUS_RATIO   ( 2.0L / 3.0L )
#define HUD_INDICATOR_QUARTER_TURN   1.5707963267948966
#define HUD_INDICATOR_WING_ANGLE     0.075
#define HUD_INDICATOR_WING_RATIO     0.8

// projectObjectToScreen's constants.
#define HUD_BOUNDS_TARGET_QUERY      0x494
#define HUD_BOUNDS_NEAR_DEPTH        0.001f
#define HUD_BOUNDS_DEPTH             10.0f
#define HUD_BOUNDS_VIEWPORT_RATIO    0.375f

// renderAiDebugOverlay's constants.
#define HUD_AI_MODE_LABEL          0x01
#define HUD_AI_MODE_MARKER         0x02
#define HUD_AI_LABEL_RANGE         250.0f
#define HUD_AI_BLIP_PULSING        0x04000000

// buildLeadIndicatorGeometry's constants.
#define HUD_LEAD_STREAM_ID           0x800
#define HUD_LEAD_LATENCY_DIVISOR     2000
#define HUD_LEAD_SOLVE_MODE          2
#define HUD_LEAD_BLEND_NEW           0.25f
#define HUD_LEAD_BLEND_OLD           0.75f
#define HUD_LEAD_LINE_IN_RANGE       0xf6
#define HUD_LEAD_LINE_OUT_OF_RANGE   0xf5
#define HUD_LEAD_ANGLE_SPAN          1.9808277f
#define HUD_LEAD_LABEL_FORMAT        "%.0fm"
#define HUD_LEAD_LABEL_SIZE          100

// renderNavPointMarkers's constants.
#define HUD_NAV_COLOR              0xf5
#define HUD_NAV_REACH_RATIO        0.75f
#define HUD_NAV_HALF_WIDTH_RATIO   0.495f
#define HUD_NAV_DEFAULT_NAME       "nav point"
#define HUD_NAV_LABEL_FORMAT       "%s (%i m)"
#define HUD_NAV_TEXT_SIZE          256
#define HUD_NAV_NEAR_RANGE         0x7d

#define HUD_RETICLE_TEAM_FIRST     0xf0
#define HUD_RETICLE_TEAM_NEUTRAL   0xf9

// drawPulsingContactTriangle's constants.
#define HUD_TRIANGLE_FIRST_COLOR   0xf0             // the same run of palette entries as the radar's brackets
#define HUD_TRIANGLE_STATE_SHIFT   27
#define HUD_TRIANGLE_STATE_MASK    3
#define HUD_TRIANGLE_STEPS_PER_SECOND  10.0f
#define HUD_TRIANGLE_STEPS         6
#define HUD_TRIANGLE_PEAK          3

namespace SimGui
{

// Set when the tracked target changes and when buildLeadIndicatorGeometry has no
// intercept solution; consumed by buildLeadIndicatorGeometry, which then restarts its blend.
bool gHudReticleTargetChanged;

bool gHudReticleTargetChangedLatch;

//@WRITTEN 0x0051d1f0 SimGui::HudMtrAimReticle::HudMtrAimReticle
HudMtrAimReticle::HudMtrAimReticle()
{
   m_resourceSets[ 0 ].fontTag = IDFNT_HUD_LOW_RES;
   m_items[ 0 ].secondArrayTag = IDPBA_RETICAL_LOW;
   m_items[ 0 ].firstArrayTag = IDPBA_LEAD_LOW;
   m_items[ 0 ].leadIconOffset.set( -11, -13 );
   m_items[ 0 ].leadArrowTipY = 7;
   m_items[ 0 ].leadArrowBaseY = 0xb;
   m_items[ 0 ].leadArrowHalfWidth = 2;
   m_items[ 0 ].leadDistanceTextOffset.set( 15, -19 );
   m_items[ 0 ].bracketThickness = 1;
   m_items[ 0 ].bracketArmLength = 5;
   m_items[ 0 ].navLabelSideArrowLength = 4;
   m_items[ 0 ].navLabelRaise = 10;
   m_items[ 0 ].navPointerWidth = 2;
   m_items[ 0 ].navMarkerHeight = 0;
   m_items[ 0 ].navLabelMinHalfWidth = 0xf;
   m_resourceSets[ 1 ].fontTag = IDFNT_HUD_HIGH_RES;
   m_items[ 1 ].secondArrayTag = IDPBA_RETICAL;
   m_items[ 1 ].firstArrayTag = IDPBA_LEAD;
   m_items[ 1 ].leadIconOffset.set( -23, -26 );
   m_items[ 1 ].leadArrowTipY = 0xf;
   m_items[ 1 ].leadArrowBaseY = 0x18;
   m_items[ 1 ].leadArrowHalfWidth = 3;
   m_items[ 1 ].leadDistanceTextOffset.set( 18, -32 );
   m_items[ 1 ].bracketThickness = 2;
   m_items[ 1 ].bracketArmLength = 10;
   m_items[ 1 ].navLabelSideArrowLength = 8;
   m_items[ 1 ].navLabelRaise = 0x14;
   m_items[ 1 ].navPointerWidth = 2;
   m_items[ 1 ].navMarkerHeight = 0;
   m_items[ 1 ].navLabelMinHalfWidth = 0x1e;
   m_trackedTarget = 0;
}

// HudMtrCtrl's, then the control spans the HUD manager's whole client area less one pixel in
// each direction.
//@WRITTEN 0x0051d380 SimGui::HudMtrAimReticle::setCanvasMeetsMinimumResolution
void HudMtrAimReticle::setCanvasMeetsMinimumResolution( Int32 ok )
{
   Parent::setCanvasMeetsMinimumResolution( ok );
   Control *content = dynamic_cast<Control *>( manager->findObject( HudManagerObjectId ) );
   Point2I span = content->extent;
   position.set( 0, 0 );
   extent.set( span.x - 1, span.y - 1 );
}

//---------------------------------------------------------------------------------------------
// slot 30.  While a phase animation runs the meter only finishes it.  Otherwise, with a shown reticle on
// a vehicle, the HUD manager's camera is locked with an identity transform and, for the vehicle's tracked target: the
// target's own point (vehicle-like objects answer vslot 0x11c, anything else the 0x495 query) is found, the lead indicator
// is built (buildLeadIndicatorGeometry) and the target projected, bracketed (drawHudElementForMode) and indicated
// (projectHudIndicator); then the reticle bitmap -- the charging weapon's ready/idle one, or the near/far one when the lead
// point is within HUD_RETICLE_NEAR_PIXELS of the aim point -- is centred on the aim point, the AI debug overlay and the nav
// point markers are drawn, and the camera is unwound.
static inline Weapon *selectedWeaponOf( Vehicle *vehicle )
{
   return vehicle->weaponArray ? vehicle->weaponArray->getSelectedWeapon() : 0;
}

//@WRITTEN 0x0051d3f8 SimGui::HudMtrAimReticle::onRender
void HudMtrAimReticle::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   if( phaseTick() )
   {
      if( m_phaseMode == 2 )
         setVisible( false );
      m_phaseMode = 0;
      return;
   }
   if( !m_isShown || !m_watchedVehicle || !extent.x || !extent.y )
      return;
   HudManager *hud = dynamic_cast<HudManager *>( manager->findObject( HudManagerObjectId ) );
   if( !hud )
      return;
   TS::Camera *camera = hud->getCamera();
   TMat3F identity;
   identity.identity();
   camera->lock();
   camera->pushTransform( identity );
   Point2I aimAt;
   computeHudProjection( &aimAt );
   surface->setZTest( 0 );
   surface->setFillMode( GFX_FILL_CONSTANT );
   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setTransparency( false );
   surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
   Point2I leadAt;
   SSMountNodeQuery query;
   query.type = HUD_RETICLE_TARGET_QUERY;
   bool built = false;
   bool haveTarget;
   SimObject *target = m_watchedVehicle->trackedTarget;
   aimAt += offset;
   leadAt += offset;
   if( target )
   {
      haveTarget = false;
      Point3F worldPoint;
      Point3F position;
      Point3F objectPoint;
      if( target != m_trackedTarget )
      {
         gHudReticleTargetChanged = true;
         m_trackedTarget = target;
      }
      if( target->getType() & HUD_RETICLE_TYPE_VEHICLE_LIKE )
      {
         Vehicle *vehicle = static_cast<Vehicle *>( target );
         haveTarget = true;
         vehicle->getRegionPoint( HUD_RETICLE_TARGET_MODE, &objectPoint );
         position = vehicle->getTransform().p;
         m_mul( objectPoint, vehicle->getTransform(), &worldPoint );
      }
      else if( target->processQuery( (SimQuery *) &query ) )
      {
         haveTarget = true;
         position = query.tmat.p;
         m_mul( query.nodePosition, query.tmat, &worldPoint );
      }
      if( haveTarget )
      {
         built = buildLeadIndicatorGeometry( surface, camera, hud->getRenderContext()->getPointArray(), &worldPoint, &position, &leadAt );
         ProjectedBounds bounds;
         TS::TransformedVertex vertex;
         if( projectObjectToScreen( camera, &vertex, &bounds ) )
            drawHudElementForMode( surface, camera, &vertex, &bounds );
         projectHudIndicator( surface, camera, &worldPoint, &aimAt );
      }
   }
   Point2I bitmapAt( aimAt.x - ( m_items[ m_canvasMeetsMinimumResolution ].secondArray->getBitmap( 0 )->width >> 1 ),
                     aimAt.y - ( m_items[ m_canvasMeetsMinimumResolution ].secondArray->getBitmap( 0 )->height >> 1 ) );
   Weapon *weapon = selectedWeaponOf( m_watchedVehicle );
   if( weapon && weapon->typeDefinition->hasChargeTime )
   {
      GFXBitmap *bitmap = m_items[ m_canvasMeetsMinimumResolution ].secondArray->getBitmap( m_watchedVehicle->tryFireSelectedWeapon() ? HUD_RETICLE_BITMAP_READY : 0 );
      surface->drawBitmap2d( bitmap, &bitmapAt, GFX_FLIP_NONE );
   }
   else
   {
      bool aimed = built && abs( leadAt.x - aimAt.x ) < HUD_RETICLE_NEAR_PIXELS && abs( leadAt.y - aimAt.y ) < HUD_RETICLE_NEAR_PIXELS;
      surface->drawBitmap2d( m_items[ m_canvasMeetsMinimumResolution ].secondArray->getBitmap( aimed ), &bitmapAt, GFX_FLIP_NONE );
   }
   renderAiDebugOverlay( surface, camera );
   renderNavPointMarkers( surface, camera, &offset );
   camera->popTransform();
   camera->unlock();
}

// Where the aim direction (the vehicle's angles relative to its base angles) lands in the control:
// the tangent of each angular offset over the tangent of the scope's field of view, scaled by half
// the control's extent and centred.  A zero tangent (or a zero-width control) answers the centre.
//@WRITTEN 0x0051d95c SimGui::HudMtrAimReticle::computeHudProjection
void HudMtrAimReticle::computeHudProjection( Point2I *out )
{
   Point2I frameGuess;   // original reserves 8 bytes below scopeTan; never read
   float scopeTan;
   float yawRatio;
   float aspect;
   float angle;
   float width;
   float height;
   float fieldTan;
   float pitchRatio;
   EulerF aim = m_watchedVehicle->weaponAimAngles;
   EulerF base = m_watchedVehicle->aimAngles;
   scopeTan = tan( m_watchedVehicle->updateScopeRangeExtents() );
   if( scopeTan == 0.0f )
   {
      out->set( extent.x >> 1, extent.y >> 1 );
      return;
   }
   yawRatio = tan( aim.z - base.z ) / scopeTan;
   out->x = (Int32) ( -yawRatio * (float) ( extent.x >> 1 ) );
   out->x += extent.x >> 1;
   aspect = (float) extent.y * scopeTan;
   if( aspect == 0.0f && extent.x == 0 )
   {
      out->set( extent.x >> 1, extent.y >> 1 );
      return;
   }
   width = (float) extent.x;
   height = aspect;
   angle = atan2( height, width );
   fieldTan = tan( angle );
   if( fieldTan == 0.0f )
   {
      out->set( extent.x >> 1, extent.y >> 1 );
      return;
   }
   pitchRatio = tan( aim.x - base.x ) / fieldTan;
   out->y = (Int32) ( -pitchRatio * (float) ( extent.y >> 1 ) );
   out->y += extent.y >> 1;
}

//---------------------------------------------------------------------------------------------
// Is the point inside the control's extent?
//@WRITTEN 0x0051db30 SimGui::HudMtrAimReticle::pointWithinMapExtent
bool HudMtrAimReticle::pointWithinMapExtent( const Point3F *point )
{
   if( !( point->x >= 0.0f && point->y >= 0.0f && (float) extent.x > point->x && (float) extent.y > point->y ) )
      return false;
   return true;
}

}  // namespace SimGui

namespace SimGui
{

//---------------------------------------------------------------------------------------------
// The lead indicator.  With a selected weapon (none: nothing is built) whose definition allows it and
// the computer powered, the intercept point is solved for the tracked target (the lead time being the net stream's update
// delay plus its round trip, over HUD_LEAD_LATENCY_DIVISOR); otherwise the target's own point stands in and the blend
// restarts.  The vector from `position` to that point is blended into the smoothed lead (a quarter new, three quarters old,
// or taken whole after a restart), a line is drawn from the target's point to the lead point (palette entry
// HUD_LEAD_LINE_IN_RANGE when the lead lies within the weapon's range band, HUD_LEAD_LINE_OUT_OF_RANGE outside), and if the
// lead projects on screen its screen point is answered in `leadAt`, the weapon's range bitmap is drawn there, a triangle
// aimed along an angle that grows with the range through the band is filled (only when all three corners are inside the
// control) and the distance is printed beside it.  Answers whether the lead point was on screen.
//@WRITTEN 0x0051db74 SimGui::HudMtrAimReticle::buildLeadIndicatorGeometry
bool HudMtrAimReticle::buildLeadIndicatorGeometry( GFXSurface *surface, TS::Camera *camera, TS::PointArray *points,
                                                   const Point3F *worldPoint, const Point3F *position, Point2I *leadAt )
{
   Weapon *weapon = selectedWeaponOf( m_watchedVehicle );
   if( !weapon )
      return false;
   Point3F lead;
   if( weapon->definitionDoesNotLandOnTerrain() && m_watchedVehicle->computerRecord.exceedsLeadThreshold() )
   {
      float flightTime = 0.0f;
      Net::PacketStream *stream = static_cast<Net::PacketStream *>( manager->findObject( HUD_LEAD_STREAM_ID ) );
      if( stream )
      {
         DNet::VC *connection = stream->getVC();
         if( connection )
            flightTime = (float) ( (UInt32) ( stream->getUpdateDelay() + connection->getAverageRTT() ) / HUD_LEAD_LATENCY_DIVISOR );
      }
      if( !weapon->solveInterceptPoint( m_watchedVehicle, m_watchedVehicle->trackedTarget, &lead, flightTime, HUD_LEAD_SOLVE_MODE ) )
         return false;
   }
   else
   {
      lead = *worldPoint;
      gHudReticleTargetChanged = true;
   }
   Point3F delta = lead - *position;
   if( gHudReticleTargetChanged )
   {
      m_leadSmoothed = delta;
      gHudReticleTargetChanged = false;
   }
   else
   {
      m_leadSmoothed.x = HUD_LEAD_BLEND_NEW * delta.x + HUD_LEAD_BLEND_OLD * m_leadSmoothed.x;
      m_leadSmoothed.y = HUD_LEAD_BLEND_NEW * delta.y + HUD_LEAD_BLEND_OLD * m_leadSmoothed.y;
      m_leadSmoothed.z = HUD_LEAD_BLEND_NEW * delta.z + HUD_LEAD_BLEND_OLD * m_leadSmoothed.z;
   }
   lead = delta + *position;
   Point3F fromVehicle = *position;
   fromVehicle -= m_watchedVehicle->getTransform().p;
   float distance = fromVehicle.len();
   float farthest = ( (SSProjectileDefinitionRecord *) weapon->projectileDef )->range;
   float nearest = ( (SSProjectileDefinitionRecord *) weapon->projectileDef )->armDistance;
   bool inRange = !( distance > farthest || distance < nearest );
   Int32 start = points->addPoint( *worldPoint );
   Int32 end = points->addPoint( lead );
   points->drawLine( start, end, inRange ? HUD_LEAD_LINE_IN_RANGE : HUD_LEAD_LINE_OUT_OF_RANGE );
   bool drawn = false;
   TS::TransformedVertex vertex;
   camera->transformProject( lead, &vertex );
   if( vertex.fStatus & TS::TransformedVertex::Projected )
   {
      leadAt->set( (Int32) vertex.fPoint.x, (Int32) vertex.fPoint.y );
      Point2I iconAt = *leadAt;
      iconAt += m_items[ m_canvasMeetsMinimumResolution ].leadIconOffset;
      drawn = true;
      surface->drawBitmap2d( m_items[ m_canvasMeetsMinimumResolution ].firstArray->getBitmap( inRange ? HUD_RETICLE_BITMAP_NEAR : 0 ), &iconAt, GFX_FLIP_NONE );
      float span = HUD_LEAD_ANGLE_SPAN;
      float slope = span / ( farthest - nearest );
      float angle = ( distance - nearest ) * slope;
      if( angle > M_PI )
         angle = (float) M_PI;
      float lowest = 0.0f - ( M_PI - span );
      if( angle < lowest )
         angle = lowest;
      float sine = m_sin( angle );
      float cosine = m_cos( angle );
      surface->setAlphaSource( GFX_ALPHA_NONE );
      Point2I tip( 0, m_items[ m_canvasMeetsMinimumResolution ].leadArrowTipY );
      Point2I left( -m_items[ m_canvasMeetsMinimumResolution ].leadArrowHalfWidth, m_items[ m_canvasMeetsMinimumResolution ].leadArrowBaseY );
      Point2I right( m_items[ m_canvasMeetsMinimumResolution ].leadArrowHalfWidth, m_items[ m_canvasMeetsMinimumResolution ].leadArrowBaseY );
      Point3F first( tip.x * cosine + tip.y * sine + leadAt->x + 1.0f, -sine * tip.x + tip.y * cosine + leadAt->y, 1.0f );
      Point3F second( left.x * cosine + left.y * sine + leadAt->x + 1.0f, -sine * left.x + left.y * cosine + leadAt->y, 1.0f );
      Point3F third( right.x * cosine + right.y * sine + leadAt->x + 1.0f, -sine * right.x + right.y * cosine + leadAt->y, 1.0f );
      if( pointWithinMapExtent( &first ) && pointWithinMapExtent( &second ) && pointWithinMapExtent( &third ) )
      {
         surface->setFillMode( GFX_FILL_CONSTANT );
         surface->setFillColor( HUD_INDICATOR_COLOR );
         surface->addVertex( &first, (DWORD) 0 );
         surface->addVertex( &third, (DWORD) 0 );
         surface->addVertex( &second, (DWORD) 0 );
         surface->emitPoly();
      }
      surface->setAlphaSource( GFX_ALPHA_NONE );
      char text[ HUD_LEAD_LABEL_SIZE ];
      sprintf( text, HUD_LEAD_LABEL_FORMAT, distance );
      Point2I textAt( leadAt->x - m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( text ), leadAt->y );
      textAt += m_items[ m_canvasMeetsMinimumResolution ].leadDistanceTextOffset;
      surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &textAt, text );
      surface->setAlphaSource( GFX_ALPHA_CONSTANT );
      surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
   }
   return drawn;
}

//---------------------------------------------------------------------------------------------
// The off-screen indicator for a world point: when the camera does not project the point, a small
// triangle is drawn on a circle around the aim point, pointing toward where the point lies.  The point is run through
// the camera by hand (the screen transform, then the depth the camera divides by); its projected offset from the aim
// point gives the direction (flipped when the point is behind the camera, and the vertical part then scaled by how
// directly behind it is), the circle's radius is two thirds of the first reticle bitmap's width, and the triangle's
// two back corners are the same direction turned by HUD_INDICATOR_WING_ANGLE either way at HUD_INDICATOR_WING_RATIO of
// the radius.
//@WRITTEN 0x0051e78c SimGui::HudMtrAimReticle::projectHudIndicator
void HudMtrAimReticle::projectHudIndicator( GFXSurface *surface, TS::Camera *camera, const Point3F *worldPoint, Point2I *aimAt )
{
   Point2I delta;
   TS::TransformedVertex visible;
   camera->transformProject( *worldPoint, &visible );
   if( visible.fStatus & TS::TransformedVertex::Projected )
      return;
   TS::TransformedVertex vertex;
   TMat3F const &toc = camera->getTOC();
   m_mul( *worldPoint, camera->getTOS(), (Point3F *) &vertex.fTransformedPoint );
   vertex.fTransformedPoint.w = ( worldPoint->x * toc.m[ 0 ][ 1 ] + worldPoint->y * toc.m[ 1 ][ 1 ] + worldPoint->z * toc.m[ 2 ][ 1 ] + toc.p.y ) / camera->getNearDist();
   camera->project( &vertex );
   delta.x = (Int32) vertex.fPoint.x;
   delta.y = (Int32) vertex.fPoint.y;
   delta -= *aimAt;
   if( vertex.fPoint.z < 0.0f )
   {
      delta.x = -delta.x;
      delta.y = -delta.y;
      Point3F forward;
      camera->getTCW().getRow( HUD_INDICATOR_FORWARD_ROW, &forward );
      Point3F toPoint = *worldPoint;
      toPoint -= camera->getTCW().p;
      toPoint.normalizef();
      float directness = m_dot( forward, toPoint );
      directness = directness * 2.0f + 1.0f;
      delta.y = (Int32) ( delta.y * directness );
   }
   Int32 radius = (Int32) ( m_items[ m_canvasMeetsMinimumResolution ].secondArray->getBitmap( 0 )->width * HUD_INDICATOR_RADIUS_RATIO );
   if( delta.x == 0 && delta.y == 0 )
      delta.y = 1;
   float angle;
   float dx = delta.x;
   float dy = delta.y;
   angle = atan2( dy, dx ) + HUD_INDICATOR_QUARTER_TURN;
   double sine, cosine;
   m_sincos( (AngleD) angle, &sine, &cosine );
   delta.x = (Int32) ( radius * sine );
   delta.y = (Int32) ( -cosine * radius );
   Point2I left;
   m_sincos( angle + HUD_INDICATOR_WING_ANGLE, &sine, &cosine );
   left.x = (Int32) ( radius * sine * HUD_INDICATOR_WING_RATIO );
   left.y = (Int32) ( -cosine * radius * HUD_INDICATOR_WING_RATIO );
   Point2I right;
   m_sincos( angle - HUD_INDICATOR_WING_ANGLE, &sine, &cosine );
   right.x = (Int32) ( radius * sine * HUD_INDICATOR_WING_RATIO );
   right.y = (Int32) ( -cosine * radius * HUD_INDICATOR_WING_RATIO );
   delta += *aimAt;
   left += *aimAt;
   right += *aimAt;
   Point3F first( (float) delta.x, (float) delta.y, 1.0f );
   Point3F second( (float) left.x, (float) left.y, 1.0f );
   Point3F third( (float) right.x, (float) right.y, 1.0f );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setFillColor( HUD_INDICATOR_COLOR );
   surface->addVertex( &first, (DWORD) 0 );
   surface->addVertex( &second, (DWORD) 0 );
   surface->addVertex( &third, (DWORD) 0 );
   surface->emitPoly();
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
}

//---------------------------------------------------------------------------------------------
// The AI debug overlay: with the name-tag toggle on and the computer powered, every sensor contact that
// is a vehicle in front of the camera and projects on screen gets a team-coloured marker and, when it is within
// HUD_AI_LABEL_RANGE of the watched vehicle (or "$Gui::DebugAI" is set), its display name.  The marker is a small triangle
// below the contact's point; a contact flagged HUD_AI_BLIP_PULSING instead gets a larger one with a pulsing triangle drawn
// in it (drawPulsingContactTriangle).  The mode byte is a constant 3, both the marker and the label.

// Name tags are shown while the vehicle's computer is powered and its name-tag toggle is on.
static inline bool showsNameTags( Vehicle *vehicle )
{
   return vehicle->computerRecord.exceedsLabelsThreshold() && vehicle->nameTagEnabled;
}

//@WRITTEN 0x0051ed68 SimGui::HudMtrAimReticle::renderAiDebugOverlay
void HudMtrAimReticle::renderAiDebugOverlay( GFXSurface *surface, TS::Camera *camera )
{
   Vector<Sensor::Blip> &contacts = m_watchedVehicle->sensorRecord.contacts;
   if( !showsNameTags( m_watchedVehicle ) )
      return;
   UInt8 mode = HUD_AI_MODE_MARKER | HUD_AI_MODE_LABEL;
   Point3F cameraAt = camera->getTCW().p;
   Point3F forward;
   camera->getTCW().getRow( HUD_INDICATOR_FORWARD_ROW, &forward );
   Point2I at;
   const char *label;
   Int32 cell = m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getHeight();
   if( cell % 2 == 1 )
      cell++;
   Int32 pad = m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getSpacing() * 2;
   PlayerManager *players = PlayerManager::get( manager );
   if( !players )
      return;
   Point3F middle;
   TS::TransformedVertex projected;
   Point3F ownAt = m_watchedVehicle->getTransform().p;
   for( Int32 i = 0; i < contacts.size(); i++ )
   {
      Sensor::Blip *blip = &contacts[ i ];
      SimObject *object = manager->findObject( blip->objectId );
      if( !object )
         continue;
      if( !( object->getType() & HUD_RETICLE_TYPE_VEHICLE_LIKE ) )
         continue;
      Vehicle *other = static_cast<Vehicle *>( object );
      Box3F box = other->getBoundingBox();
      middle.x = ( box.fMax.x + box.fMin.x ) * 0.5f;
      middle.y = ( box.fMax.y + box.fMin.y ) * 0.5f;
      middle.z = box.fMax.z;
      Point3F toObject = middle - cameraAt;
      if( !( m_dot( forward, toObject ) > 0.0f ) )
         continue;
      camera->transformProject( middle, &projected );
      if( !( projected.fStatus & TS::TransformedVertex::Projected ) )
         continue;
      at.set( (Int32) projected.fPoint.x, (Int32) projected.fPoint.y );
      if( mode & HUD_AI_MODE_MARKER )
         at.x -= cell >> 2;
      if( Console->getBoolVariable( "$Gui::DebugAI", false ) || ( m_distf( ownAt, other->getTransform().p ) <= HUD_AI_LABEL_RANGE && ( mode & HUD_AI_MODE_LABEL ) ) )
      {
         label = other->getDisplayName( m_watchedVehicle->team );
         at.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( label ) >> 1;
         if( mode & HUD_AI_MODE_MARKER )
            at.x -= pad >> 1;
      }
      else
         label = 0;
      if( mode & HUD_AI_MODE_MARKER )
      {
         Int32 color;
         switch( blip->teamMask )
         {
            case TeamMaskYellow: color = HUD_RETICLE_TEAM_FIRST;       break;
            case TeamMaskBlue: color = HUD_RETICLE_TEAM_FIRST + 1;   break;
            case TeamMaskRed: color = HUD_RETICLE_TEAM_FIRST + 2;   break;
            case TeamMaskPurple: color = HUD_RETICLE_TEAM_FIRST + 3;   break;
            case 0: color = HUD_RETICLE_TEAM_NEUTRAL;     break;
         }
         Int32 size = cell >> 1;
         Point3F first, second, third;
         if( blip->objectFlags & HUD_AI_BLIP_PULSING )
         {
            Point2I centre( at.x + size, at.y + size );
            float full = (float) ( cell * 2 );
            size = cell;
            first.set( centre.x - size, centre.y - size, 1.0f );
            second.set( centre.x + size, centre.y - size, 1.0f );
            third.set( centre.x, centre.y + size, 1.0f );
            surface->setFillMode( GFX_FILL_CONSTANT );
            surface->setFillColor( color );
            surface->addVertex( &first, (DWORD) 0 );
            surface->addVertex( &second, (DWORD) 0 );
            surface->addVertex( &third, (DWORD) 0 );
            surface->emitPoly();
            surface->setConstantAlpha( 1.0f );
            drawPulsingContactTriangle( surface, blip, m_canvasMeetsMinimumResolution, centre, (float) ( cell >> 1 ), manager->getCurrentTime() );
            surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
         }
         else
         {
            first.set( (float) at.x, (float) at.y, 1.0f );
            second.set( (float) ( at.x + cell ), (float) at.y, 1.0f );
            third.set( (float) ( at.x + size ), (float) ( at.y + cell ), 1.0f );
            surface->setFillMode( GFX_FILL_CONSTANT );
            surface->setFillColor( color );
            surface->addVertex( &first, (DWORD) 0 );
            surface->addVertex( &second, (DWORD) 0 );
            surface->addVertex( &third, (DWORD) 0 );
            surface->emitPoly();
         }
         at.x += cell;
      }
      if( ( mode & HUD_AI_MODE_LABEL ) && label )
      {
         if( mode & HUD_AI_MODE_MARKER )
            at.x += pad;
         surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &at, label );
      }
   }
}

//---------------------------------------------------------------------------------------------
// The ordered nav point's marker.  With an order target (Vehicle::refreshOrderTargetEntry; none: nothing is
// drawn) the marker's world point, raised by the item's height, is pulled in to HUD_NAV_REACH_RATIO of the camera's far
// distance when farther.  If the camera does not project it the point is replaced by the one on the screen edge in its
// direction: the camera's right-hand edge ray (or left, by the side the marker lies on) is taken level with the vehicle's
// up axis, the angle between it and the direction to the marker turned about that axis, and the two projected components of the
// direction onto the turned frame rebuild the point; if that is still not projected nothing more is drawn.  The projected point
// is then clamped into the control (the arrow flag drops to false where it is moved) and the marker drawn: a leader line and
// base plate when the point is inside, else an arrow on the edge pointing at it, and the name and distance above the label
// unless the label had to be moved below the control's top.  The marker's animation is then advanced, forward when it is nearer
// than HUD_NAV_NEAR_RANGE.
//@WRITTEN 0x0051f740 SimGui::HudMtrAimReticle::renderNavPointMarkers
void HudMtrAimReticle::renderNavPointMarkers( GFXSurface *surface, TS::Camera *camera, Point2I *offset )
{
   ESNavMarker *target = m_watchedVehicle->refreshOrderTargetEntry();
   if( !target )
      return;
   Int32 cellOffsetX = m_items[ m_canvasMeetsMinimumResolution ].navLabelSideArrowLength;
   Int32 cellOffsetY = m_items[ m_canvasMeetsMinimumResolution ].navLabelRaise;
   Int32 arrowWidth = m_items[ m_canvasMeetsMinimumResolution ].navPointerWidth;
   float height = m_items[ m_canvasMeetsMinimumResolution ].navMarkerHeight;
   Int32 minWidth = m_items[ m_canvasMeetsMinimumResolution ].navLabelMinHalfWidth;
   Point2I label;
   Point2I screen;
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setFillMode( GFX_FILL_CONSTANT );
   surface->setFillColor( HUD_NAV_COLOR );
   bool onScreen = true;
   Point3F markerAt;
   TS::TransformedVertex projected;
   markerAt = target->getTransform().p;
   markerAt.z = height + markerAt.z;
   Point3F cameraAt = camera->getTCW().p;
   Point3F toMarker = markerAt - cameraAt;
   Int32 range = (Int32) toMarker.lenf();
   float reach = HUD_NAV_REACH_RATIO * camera->getFarDist();
   if( range > reach )
   {
      toMarker *= reach / range;
      markerAt = toMarker + cameraAt;
   }
   camera->transformProject( markerAt, &projected );
   if( !( projected.fStatus & TS::TransformedVertex::Projected ) )
   {
      onScreen = false;
      Point3F up;
      Point3F right;
      camera->getTCW().getRow( 0, &right );
      camera->getTCW().getRow( 2, &up );
      Point3F forward;
      camera->getTCW().getRow( 1, &forward );
      RectF view = camera->getWorldViewport();
      Point3F vehicleUp;
      m_watchedVehicle->getTransform().getRow( 2, &vehicleUp );
      float side = m_dot( right, toMarker );
      Point3F ahead = forward;
      ahead *= camera->getNearDist();
      Point3F half = right;
      half *= ( view.upperL.x - view.lowerR.x ) * HUD_NAV_HALF_WIDTH_RATIO;
      Point3F edge;
      if( side > 0.0f )
      {
         edge = ahead - half;
         edge.normalize();
      }
      else
      {
         edge = ahead + half;
         edge.normalize();
      }
      Point3F flatEdge = vehicleUp;
      flatEdge *= -m_dot( edge, vehicleUp );
      flatEdge += edge;
      flatEdge.normalize();
      Point3F flatMarker = vehicleUp;
      flatMarker *= -m_dot( toMarker, vehicleUp );
      flatMarker += toMarker;
      flatMarker.normalize();
      float cosine = m_dot( flatEdge, flatMarker );
      if( cosine > 1.0f )
         cosine = 1.0f;
      else if( cosine < -1.0f )
         cosine = -1.0f;
      float angle = m_acosSafe( cosine );   // stable build: a NaN (zero-length vector normalized) gives 0
      if( side < 0.0f )
         angle = -1.0f * angle;
      AngAxisF turn( vehicleUp, angle );
      RMat3F rotation;
      turn.makeMatrix( &rotation );
      Point3F turnedEdge;
      m_mul( edge, rotation, &turnedEdge );
      float along = m_dot( turnedEdge, toMarker );
      Point3F turnedUp;
      m_mul( up, rotation, &turnedUp );
      float across = m_dot( turnedUp, toMarker );
      Point3F alongPart = edge;
      alongPart *= along;
      Point3F acrossPart = up;
      acrossPart *= across;
      Point3F edgePoint = alongPart + acrossPart + cameraAt;
      camera->transformProject( edgePoint, &projected );
      if( !( projected.fStatus & TS::TransformedVertex::Projected ) )
      {
         surface->setAlphaSource( GFX_ALPHA_CONSTANT );
         surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
         return;
      }
   }
   screen.set( (Int32) projected.fPoint.x, (Int32) projected.fPoint.y );
   label = screen;
   label.y -= cellOffsetY;
   const char *name = target->nameString;
   if( !name || !*name )
      name = HUD_NAV_DEFAULT_NAME;
   char text[ HUD_NAV_TEXT_SIZE ];
   sprintf( text, HUD_NAV_LABEL_FORMAT, name, range );
   GFXFont *font = &*m_resourceSets[ m_canvasMeetsMinimumResolution ].font;
   Int32 cell = ( font->fi.fontHeight * font->fi.scale.y ) >> 16;
   Int32 halfWidth = text ? m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( text ) >> 1 : 0;
   Int32 labelWidth = halfWidth + cellOffsetX;
   Int32 margin = max( minWidth, labelWidth ) + 4;
   Int32 rowHeight = cellOffsetY + cell + ( cell >> 1 );
   RectI bounds;
   bounds.upperL = bounds.lowerR = *offset;
   bounds.lowerR += extent;
   if( bounds.upperL.y + ( cell >> 1 ) > screen.y )
   {
      surface->setAlphaSource( GFX_ALPHA_CONSTANT );
      surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
      return;
   }
   if( bounds.upperL.x + margin > label.x )
   {
      label.x = margin + bounds.upperL.x;
      onScreen = false;
   }
   else if( bounds.lowerR.x - margin < label.x )
   {
      label.x = bounds.lowerR.x - margin;
      onScreen = false;
   }
   bool belowTop = true;
   if( bounds.upperL.y > label.y )
   {
      label.y = bounds.upperL.y;
      belowTop = false;
   }
   if( bounds.lowerR.y - 1 < screen.y )
      screen.y = bounds.lowerR.y - 1;
   Point3F first, second, third, fourth;
   if( onScreen )
   {
      first.set( (float) ( label.x - ( arrowWidth >> 1 ) ), (float) label.y, 1.0f );
      second.set( (float) arrowWidth + first.x, first.y, 1.0f );
      third.set( (float) ( ( arrowWidth >> 1 ) + screen.x ), (float) screen.y, 1.0f );
      fourth.set( third.x - (float) arrowWidth, third.y, 1.0f );
      surface->addVertex( &first, (DWORD) 0 );
      surface->addVertex( &second, (DWORD) 0 );
      surface->addVertex( &third, (DWORD) 0 );
      surface->emitPoly();
      surface->addVertex( &third, (DWORD) 0 );
      surface->addVertex( &fourth, (DWORD) 0 );
      surface->addVertex( &first, (DWORD) 0 );
      surface->emitPoly();
      first.y = third.y;
      second.y = fourth.y;
      first.x -= 1.0f;
      second.x = 1.0f + second.x;
      third.x = 1.0f + third.x;
      third.y = 2.0f + third.y;
      fourth.x -= 1.0f;
      fourth.y = 2.0f + fourth.y;
      surface->addVertex( &first, (DWORD) 0 );
      surface->addVertex( &second, (DWORD) 0 );
      surface->addVertex( &third, (DWORD) 0 );
      surface->emitPoly();
      surface->addVertex( &third, (DWORD) 0 );
      surface->addVertex( &fourth, (DWORD) 0 );
      surface->addVertex( &first, (DWORD) 0 );
      surface->emitPoly();
   }
   else
   {
      if( ( bounds.lowerR.x >> 1 ) > label.x )
      {
         first.set( (float) ( label.x - halfWidth - 3 ), (float) ( label.y - cell ), 1.0f );
         second.set( first.x, (float) ( label.y - ( cell >> 1 ) ), 1.0f );
         third.set( first.x - (float) cellOffsetX, ( first.y + second.y ) * 0.5f, 1.0f );
      }
      else
      {
         first.set( (float) ( label.x + halfWidth + 3 ), (float) ( label.y - ( cell >> 1 ) ), 1.0f );
         second.set( first.x, (float) ( label.y - cell ), 1.0f );
         third.set( (float) cellOffsetX + first.x, ( first.y + second.y ) * 0.5f, 1.0f );
      }
      surface->addVertex( &first, (DWORD) 0 );
      surface->addVertex( &second, (DWORD) 0 );
      surface->addVertex( &third, (DWORD) 0 );
      surface->emitPoly();
   }
   surface->setAlphaSource( GFX_ALPHA_NONE );
   if( belowTop )
   {
      Point2I textAt = label;
      textAt.y -= cell + ( cell >> 1 );
      textAt.x -= halfWidth;
      surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &textAt, text );
   }
   markerAt -= m_watchedVehicle->getTransform().p;
   target->advanceAnimation( range < HUD_NAV_NEAR_RANGE );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );
}

//---------------------------------------------------------------------------------------------
// The screen bounds of the tracked target's bounding box.  The target answers the 0x494 query (its team
// mask is kept for drawHudElementForMode, and its shape instance must exist).  The shape's bounding box is taken into camera
// space through the target's transform; its centre must lie in front of the camera, the box's three edge vectors are scaled by
// the box extents, and each of the eight corners is projected by hand against the depth HUD_BOUNDS_DEPTH.  The extremes of
// the eight points give the four margins the camera's projectRadius makes of the distances between the centre's projection
// and them (each capped at HUD_BOUNDS_VIEWPORT_RATIO of the viewport's size), and the centre is projected into `vertex`.
//@WRITTEN 0x00520bc8 SimGui::HudMtrAimReticle::projectObjectToScreen
bool HudMtrAimReticle::projectObjectToScreen( TS::Camera *camera, TS::TransformedVertex *vertex, ProjectedBounds *bounds )
{
   SimObject *const target = m_watchedVehicle->trackedTarget;
   SSTargetQueryReply query;
   query.type = HUD_BOUNDS_TARGET_QUERY;
   query.teamMask = 0;
   query.definitionBase = 0;
   query.displayText = 0;
   if( !target->processQuery( &query ) )
      return false;
   m_targetTeam = query.teamMask;
   TS::ShapeInstance *shape = query.shapeInstance;
   if( !shape )
      return false;
   TMat3F toCamera;
   m_mul( static_cast<SimCollideable *>( target )->getTransform(), camera->getTWC(), &toCamera );
   Point3F xAxis;
   Point3F yAxis;
   Point3F zAxis;
   toCamera.getRow( 0, &xAxis );
   toCamera.getRow( 1, &yAxis );
   toCamera.getRow( 2, &zAxis );
   Box3F shapeBox = shape->getShape().fBounds;
   Point3F middle;
   middle.x = ( shapeBox.fMax.x + shapeBox.fMin.x ) * 0.5f;
   middle.y = ( shapeBox.fMax.y + shapeBox.fMin.y ) * 0.5f;
   middle.z = ( shapeBox.fMax.z + shapeBox.fMin.z ) * 0.5f;
   Point3F centre;
   m_mul( middle, toCamera, &centre );
   if( !( centre.y >= HUD_BOUNDS_NEAR_DEPTH ) )
      return false;
   xAxis *= shapeBox.fMax.x - shapeBox.fMin.x;
   yAxis *= shapeBox.fMax.y - shapeBox.fMin.y;
   zAxis *= shapeBox.fMax.z - shapeBox.fMin.z;
   float plane = HUD_BOUNDS_DEPTH;
   Point2F corner[ 8 ];
   Point3F p;
   p = xAxis;
   p += yAxis;
   p += zAxis;
   p *= 0.5f;
   p += centre;
   corner[ 0 ].x = p.x * plane / p.y;
   corner[ 0 ].y = p.z * plane / p.y;
   p -= zAxis;
   corner[ 1 ].x = p.x * plane / p.y;
   corner[ 1 ].y = p.z * plane / p.y;
   p -= xAxis;
   corner[ 2 ].x = p.x * plane / p.y;
   corner[ 2 ].y = p.z * plane / p.y;
   p += zAxis;
   corner[ 3 ].x = p.x * plane / p.y;
   corner[ 3 ].y = p.z * plane / p.y;
   p -= yAxis;
   corner[ 4 ].x = p.x * plane / p.y;
   corner[ 4 ].y = p.z * plane / p.y;
   p -= zAxis;
   corner[ 5 ].x = p.x * plane / p.y;
   corner[ 5 ].y = p.z * plane / p.y;
   p += xAxis;
   corner[ 6 ].x = p.x * plane / p.y;
   corner[ 6 ].y = p.z * plane / p.y;
   p += zAxis;
   corner[ 7 ].x = p.x * plane / p.y;
   corner[ 7 ].y = p.z * plane / p.y;
   Point2F least = corner[ 0 ];
   Point2F most = least;
   for( Int32 i = 1; i < 8; i++ )
   {
      least.setMin( corner[ i ] );
      most.setMax( corner[ i ] );
   }
   centre.x = centre.x * plane / centre.y;
   centre.z = centre.z * plane / centre.y;
   centre.y = plane;
   bounds->toMost.x = camera->projectRadius( plane, most.x - centre.x );
   bounds->toLeast.x = camera->projectRadius( plane, centre.x - least.x );
   bounds->toMost.y = camera->projectRadius( plane, most.y - centre.z );
   bounds->toLeast.y = camera->projectRadius( plane, centre.z - least.y );
   Point2F limit;
   limit.x = (float) camera->getScreenViewport().lowerR.x;
   limit.y = (float) camera->getScreenViewport().lowerR.y;
   limit.x -= camera->getScreenViewport().upperL.x;
   limit.y -= camera->getScreenViewport().upperL.y;
   limit.x *= HUD_BOUNDS_VIEWPORT_RATIO;
   limit.y *= HUD_BOUNDS_VIEWPORT_RATIO;
   if( bounds->toMost.x > limit.x )
      bounds->toMost.x = limit.x;
   if( bounds->toMost.y > limit.y )
      bounds->toMost.y = limit.y;
   Point2F *margin = &bounds->toLeast;
   if( margin->x > limit.x )
      margin->x = limit.x;
   if( margin->y > limit.y )
      margin->y = limit.y;
   m_mul( centre, camera->getTCS(), (Point3F *) &vertex->fTransformedPoint );
   vertex->fTransformedPoint.w = plane / camera->getNearDist();
   camera->project( vertex );
   return true;
}

//---------------------------------------------------------------------------------------------
// Four L-shaped corner brackets around the projected target: the vertex is moved to each corner of
// the margins in turn and a vertical and a horizontal bar (thickness `bracketThickness`, arm length at most `bracketArmLength` and the margin) is
// filled from it, each only if its corner lies inside the camera's screen viewport.  The palette entry is the team's.
// Answers whether any corner was drawn.
//@WRITTEN 0x005213f8 SimGui::HudMtrAimReticle::drawHudElementForMode
bool HudMtrAimReticle::drawHudElementForMode( GFXSurface *surface, TS::Camera *camera, TS::TransformedVertex *vertex,
                                              const ProjectedBounds *bounds )
{
   Int32 color;
   switch( m_targetTeam )
   {
      case TeamMaskYellow: color = HUD_RETICLE_TEAM_FIRST;       break;
      case TeamMaskBlue: color = HUD_RETICLE_TEAM_FIRST + 1;   break;
      case TeamMaskRed: color = HUD_RETICLE_TEAM_FIRST + 2;   break;
      case TeamMaskPurple: color = HUD_RETICLE_TEAM_FIRST + 3;   break;
      case 0: color = HUD_RETICLE_TEAM_NEUTRAL;     break;
   }
   bool drew = false;
   Int32 thickness = m_items[ m_canvasMeetsMinimumResolution ].bracketThickness;
   Int32 arm = m_items[ m_canvasMeetsMinimumResolution ].bracketArmLength;
   Int32 shortX = min( arm, (Int32) ( bounds->toLeast.y + bounds->toMost.y ) );
   Int32 shortY = min( arm, (Int32) ( bounds->toLeast.x + bounds->toMost.x ) );
   RectI box;

   vertex->fPoint.x -= bounds->toMost.x;
   vertex->fPoint.y = bounds->toLeast.y + vertex->fPoint.y;
   if( vertex->fPoint.x > 0.0f && (float) camera->getScreenViewport().lowerR.x > vertex->fPoint.x && vertex->fPoint.y > 0.0f && (float) camera->getScreenViewport().lowerR.y > vertex->fPoint.y )
   {
      box.upperL.set( (Int32) vertex->fPoint.x, (Int32) ( vertex->fPoint.y - shortX ) );
      box.lowerR.set( (Int32) ( thickness + vertex->fPoint.x ), (Int32) vertex->fPoint.y );
      surface->drawRect2d_f( &box, color );
      box.upperL.set( (Int32) vertex->fPoint.x, (Int32) ( vertex->fPoint.y - thickness ) );
      box.lowerR.set( (Int32) ( shortY + vertex->fPoint.x ), (Int32) vertex->fPoint.y );
      surface->drawRect2d_f( &box, color );
      drew = true;
   }

   vertex->fPoint.y = vertex->fPoint.y - ( bounds->toMost.y + bounds->toLeast.y );
   if( vertex->fPoint.x > 0.0f && (float) camera->getScreenViewport().lowerR.x > vertex->fPoint.x && vertex->fPoint.y > 0.0f && (float) camera->getScreenViewport().lowerR.y > vertex->fPoint.y )
   {
      box.upperL.set( (Int32) vertex->fPoint.x, (Int32) vertex->fPoint.y );
      box.lowerR.set( (Int32) ( thickness + vertex->fPoint.x ), (Int32) ( shortX + vertex->fPoint.y ) );
      surface->drawRect2d_f( &box, color );
      box.upperL.set( (Int32) vertex->fPoint.x, (Int32) vertex->fPoint.y );
      box.lowerR.set( (Int32) ( shortY + vertex->fPoint.x ), (Int32) ( thickness + vertex->fPoint.y ) );
      surface->drawRect2d_f( &box, color );
      drew = true;
   }

   vertex->fPoint.x = bounds->toMost.x + bounds->toLeast.x + vertex->fPoint.x;
   if( vertex->fPoint.x > 0.0f && (float) camera->getScreenViewport().lowerR.x > vertex->fPoint.x && vertex->fPoint.y > 0.0f && (float) camera->getScreenViewport().lowerR.y > vertex->fPoint.y )
   {
      box.upperL.set( (Int32) ( vertex->fPoint.x - thickness ), (Int32) vertex->fPoint.y );
      box.lowerR.set( (Int32) vertex->fPoint.x, (Int32) ( shortX + vertex->fPoint.y ) );
      surface->drawRect2d_f( &box, color );
      box.upperL.set( (Int32) ( vertex->fPoint.x - shortY ), (Int32) vertex->fPoint.y );
      box.lowerR.set( (Int32) vertex->fPoint.x, (Int32) ( thickness + vertex->fPoint.y ) );
      surface->drawRect2d_f( &box, color );
      drew = true;
   }

   vertex->fPoint.y = bounds->toMost.y + bounds->toLeast.y + vertex->fPoint.y;
   if( vertex->fPoint.x > 0.0f && (float) camera->getScreenViewport().lowerR.x > vertex->fPoint.x && vertex->fPoint.y > 0.0f && (float) camera->getScreenViewport().lowerR.y > vertex->fPoint.y )
   {
      box.upperL.set( (Int32) ( vertex->fPoint.x - thickness ), (Int32) ( vertex->fPoint.y - shortX ) );
      box.lowerR.set( (Int32) vertex->fPoint.x, (Int32) vertex->fPoint.y );
      surface->drawRect2d_f( &box, color );
      box.upperL.set( (Int32) ( vertex->fPoint.x - shortY ), (Int32) ( vertex->fPoint.y - thickness ) );
      box.lowerR.set( (Int32) vertex->fPoint.x, (Int32) vertex->fPoint.y );
      surface->drawRect2d_f( &box, color );
      drew = true;
   }
   return drew;
}

//---------------------------------------------------------------------------------------------
// The item's two bitmap array tags are loaded through the resource manager and every bitmap of
// each array is flagged transparent (two bitmaps in the first array, three in the second).
//@WRITTEN 0x005219b4 SimGui::HudMtrAimReticle::loadHudElementResource
void HudMtrAimReticle::loadHudElementResource( Int32 index )
{
   Int32 i;
   if( manager )
   {
      ResourceManager *rm = SimResource::get( manager );
      if( rm )
      {
         const char *firstName = SimTagDictionary::getString( manager, m_items[ index ].firstArrayTag );
         m_items[ index ].firstArray = rm->load( firstName, true );
         for( i = 0; i < HUD_RETICLE_FIRST_ARRAY_BITMAPS; i++ )
            m_items[ index ].firstArray->getBitmap( i )->attribute |= BMA_TRANSPARENT;
         const char *secondName = SimTagDictionary::getString( manager, m_items[ index ].secondArrayTag );
         m_items[ index ].secondArray = rm->load( secondName, true );
         for( i = 0; i < HUD_RETICLE_SECOND_ARRAY_BITMAPS; i++ )
            m_items[ index ].secondArray->getBitmap( i )->attribute |= BMA_TRANSPARENT;
      }
   }
}

//---------------------------------------------------------------------------------------------
// HudMtrCtrl::onAdd, then each resolution's two bitmap arrays are loaded.
//@WRITTEN 0x00521b38 SimGui::HudMtrAimReticle::onAdd
bool HudMtrAimReticle::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   loadHudElementResource( 0 );
   loadHudElementResource( 1 );
   return true;
}

//---------------------------------------------------------------------------------------------
// See the header.
//@WRITTEN 0x00521b64 SimGui::drawPulsingContactTriangle
void drawPulsingContactTriangle( GFXSurface *surface, Sensor::Blip *blip, Int32 unused, Point2I centre, float size, float time )
{
   Int32 minimumResolution = unused;
   DWORD color = ( ( blip->objectFlags >> HUD_TRIANGLE_STATE_SHIFT ) & HUD_TRIANGLE_STATE_MASK ) + HUD_TRIANGLE_FIRST_COLOR;
   Int32 step = (Int32) ( time * HUD_TRIANGLE_STEPS_PER_SECOND ) % HUD_TRIANGLE_STEPS;
   if( step > HUD_TRIANGLE_PEAK )
      step = HUD_TRIANGLE_STEPS - step;
   size += (float) step;
   Point3F first( centre.x - size, centre.y - size, 1.0f );
   Point3F second( centre.x + size, centre.y - size, 1.0f );
   Point3F third( centre.x, centre.y + size, 1.0f );
   surface->setFillMode( GFX_FILL_CONSTANT );
   surface->setFillColor( color );
   surface->addVertex( &first, (DWORD) 0 );
   surface->addVertex( &second, (DWORD) 0 );
   surface->addVertex( &third, (DWORD) 0 );
   surface->emitPoly();
}

}  // namespace SimGui
