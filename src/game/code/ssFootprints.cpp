#include <footprints.h>
#include <ssDetailPreferences.h>
#include <simResource.h>
#include <m_dot.h>
#include <m_base.h>
#include <string.h>
#include <ts_pointArray.h>
#include <g_surfac.h>

float ssVehicleAnimationDetail = 0.0f;     // vehicleDetail output;, this unit's first static

//@WRITTEN 0x0048e9f4 Footprints::Footprints
Footprints::Footprints( Int32 tag, float width, float height )
   : points0( 5 ), points1( 5 ), points2( 5 ), points3( 5 ), boxes( 5 )
{
   bitmapTag = tag;
   halfWidth = 0.5f * width;
   scaledHeight = 0.4f * height;
   bitmap = (ResourceObject *)0;
   image = 0;
   tail = head = -1;
   float squares = height * height + width * width;
   radius = m_sqrt_RealF( squares );
   type = 0x40000000;
}

//@WRITTEN 0x0048eaec Footprints::~Footprints
Footprints::~Footprints() { if( image ) delete image; }

//@WRITTEN 0x0048eba4 Footprints::onAdd
bool Footprints::onAdd()
{
   bitmap = SimResource::loadByTag( manager, bitmapTag, true );
   image = new Image( this );
   return Parent::onAdd();
}

//---------------------------------------------------------------------------------------------
// The Herc's per-tick hook (its footprints): with no
// footprint left the trail leaves its container, and with one it joins the root container.  The
// root is found the darkstar way, `root = findObject( manager, SimRootContainerId, root )`: the
// uninitialised `root` shares a register with `this`, so the original call passes `this` as the third
// argument.  No null test on the root.
//---------------------------------------------------------------------------------------------
//@ 0x0048ec20
void Footprints::updateContainer()
{
   if( tail == -1 && getContainer() )
      getContainer()->removeObject( this );
   else if( tail != -1 && !getContainer() )
   {
      SimContainer *root;
      root = findObject( manager, SimRootContainerId, root );
      root->addObject( this );
   }
}


//@WRITTEN 0x0048ec68 Footprints::addFootprint
void Footprints::addFootprint( Point3F &point, const Point3F &normal, const TMat3F &transform )
{
   Int32 limit = (Int32)( ssVehicleAnimationDetail * 100.0f );
   if( !limit ) return;
   Int32 required = limit + 8;
   if( required > points0.size() )
   {
      Int32 live = tail <= head ? head - tail + 1 : head - tail + points0.size() + 1;
      Int32 oldCount = points0.size();
      Int32 oldBoxes = boxes.size();
      points0.setSize( required ); points1.setSize( required ); points3.setSize( required ); points2.setSize( required );
      boxes.setSize( ( ( required - 1 ) >> 3 ) + 1 );
      if( head < tail )
      {
         Vector<Point3F> tmp( 5 ); tmp.setSize( required );
         Int32 first = tail & ~7;
         memcpy( tmp.address(), points0.address() + first, ( oldCount - first ) * sizeof( Point3F ) );
         memcpy( tmp.address() + ( oldCount - first ), points0.address() + head, ( head + 1 ) * sizeof( Point3F ) );
         points0 = tmp;
         memcpy( tmp.address(), points1.address() + first, ( oldCount - first ) * sizeof( Point3F ) );
         memcpy( tmp.address() + ( oldCount - first ), points1.address() + head, ( head + 1 ) * sizeof( Point3F ) );
         points1 = tmp;
         memcpy( tmp.address(), points2.address() + first, ( oldCount - first ) * sizeof( Point3F ) );
         memcpy( tmp.address() + ( oldCount - first ), points2.address() + head, ( head + 1 ) * sizeof( Point3F ) );
         points2 = tmp;
         memcpy( tmp.address(), points3.address() + first, ( oldCount - first ) * sizeof( Point3F ) );
         memcpy( tmp.address() + ( oldCount - first ), points3.address() + head, ( head + 1 ) * sizeof( Point3F ) );
         points3 = tmp;
         Vector<Box3F> tempBoxes( 5 ); tempBoxes.setSize( boxes.size() );
         Int32 firstBox = tail >> 3, lastBox = head >> 3;
         memcpy( tempBoxes.address(), boxes.address() + firstBox, ( oldBoxes - firstBox ) * sizeof( Box3F ) );
         memcpy( tempBoxes.address() + ( oldBoxes - firstBox ), boxes.address(), ( lastBox + 1 ) * sizeof( Box3F ) );
         boxes = tempBoxes;
         tail &= 7;
         head = tail + live - 1;
      }
   }
   Point3F across, along, p0, p1, p3, p2;
   transform.getRow( 1, &along );
   m_cross( normal, along, &across ); across.normalize();
   m_cross( across, normal, &along );
   across *= halfWidth; along *= scaledHeight;
   point.x += 0.05f * normal.x;
   point.y += 0.05f * normal.y;
   point.z += 0.05f * normal.z;
   p0 = p1 = point + along;
   p0 += across; p1 -= across;
   p3 = p2 = point - along;
   p3 += across; p2 -= across;
   if( tail == -1 )
   {
      tail = head = 0;
      Box3F around;
      around.fMin = around.fMax = point;
      around.fMin.x -= radius; around.fMin.y -= radius; around.fMin.z -= radius; around.fMax.x += radius; around.fMax.y += radius; around.fMax.z += radius;
      setBoundingBox( around );
   }
   else
   {
      Int32 live = tail <= head ? head - tail + 1 : head - tail + points0.size() + 1;
      if( live + 1 > limit ) advanceTail( live + 1 - limit );
      if( ++head == points0.size() ) head = 0;
      if( tail == -1 )
      {
         Box3F &first = boxes[ 0 ];
         first.fMin = first.fMax = point;
         first.fMin.x -= radius; first.fMin.y -= radius; first.fMin.z -= radius; first.fMax.x += radius; first.fMax.y += radius; first.fMax.z += radius;
         tail = head;
      }
   }
   points0[ head ] = p0; points1[ head ] = p1;
   points2[ head ] = p2; points3[ head ] = p3;
   Box3F &box = boxes[ head >> 3 ];
   float diameter = radius * 2.0f;
   point.x -= radius; point.y -= radius; point.z -= radius;
   if( head & 7 )
   {
      box.fMin.setMin( point );
      point.x += diameter; point.y += diameter; point.z += diameter;
      box.fMax.setMax( point );
   }
   else
   {
      box.fMin = box.fMax = point;
      box.fMax.x += diameter; box.fMax.y += diameter; box.fMax.z += diameter;
   }
   Box3F bounds = getBoundingBox();
   bounds.fMin.setMin( box.fMin );
   bounds.fMax.setMax( box.fMax );
   setBoundingBox( bounds );
}

//@WRITTEN 0x0048facc Footprints::processQuery
bool Footprints::processQuery( SimQuery *query )
{
   if( query->type == SimRenderQueryImageType )
   {
      SimRenderQueryImage *render = static_cast<SimRenderQueryImage *>( query );
      render->count = 1;
      render->image[ 0 ] = image;
      SimContainer *container = getContainer();
      if( container )
      {
         const Box3F &box = getBoundingBox();
         Point3F center = box.fMin + box.fMax;
         center *= 0.5f;
         image->hazeValue = container->getHazeValue( *render->renderContext, center );
      }
      image->sortValue = 0.0f;
      image->itype = SimRenderImage::Translucent;
      return true;
   }
   else
      return Parent::processQuery( query );
}

static inline void footprintsUnion( Box3F &a, const Box3F *b )
{
   a.fMin.setMin( b->fMin );
   a.fMax.setMax( b->fMax );
}

//@WRITTEN 0x0048fba4 Footprints::advanceTail
void Footprints::advanceTail( Int32 n )
{
   Int32 count = tail <= head ? head - tail + 1 : head - tail + points0.size() + 1;
   if( count == n ) { tail = head = -1; return; }
   Int32 old = tail;
   tail += n;
   if( tail >= points0.size() ) tail -= points0.size();
   if( ( tail & ~7 ) != ( old & ~7 ) ) updateBounds();
}

static TS::VertexIndexPair footprintCorners[4] = { {0,0}, {1,1}, {2,2}, {3,3} };
static Point2F footprintTexCoords[4] = { Point2F(0,0), Point2F(1,0), Point2F(1,1), Point2F(0,1) };

//@WRITTEN 0x0048fc20 Footprints::updateBounds
void Footprints::updateBounds()
{
   Int32 start = tail >> 3;
   Int32 last = head >> 3;
   Box3F result = boxes[ start ];
   Int32 i;
   if( last < start++ )
   {
      for( i = start; i < boxes.size(); i++ ) { Box3F &b = boxes[ i ]; result.fMin.setMin( b.fMin ); result.fMax.setMax( b.fMax ); }
      start = 0;
   }
   for( i = start; i <= last; i++ ) { Box3F &b = boxes[ i ]; result.fMin.setMin( b.fMin ); result.fMax.setMax( b.fMax ); }
   setBoundingBox( result );
}

//@WRITTEN 0x0048fdbc Footprints::renderFootprints
void Footprints::renderFootprints( TS::RenderContext &rc )
{
   TS::Camera *camera = rc.getCamera(); TS::PointArray *pa = rc.getPointArray(); GFXSurface *surface = rc.getSurface();
   pa->useTextures( true ); pa->useTextures( footprintTexCoords ); pa->useIntensities( false ); pa->useBackFaceTest( true );
   surface->setFillMode( GFX_FILL_TEXTURE ); surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE ); surface->setTexturePerspective( false );
   surface->setTransparency( false ); surface->setAlphaSource( GFX_ALPHA_TEXTURE );
   surface->setTextureMap( bitmap );
   Int32 visibility = -1;
   Point3F cameraPoint = camera->getTCW().p;
   float projectedRadius = camera->projectRadius( 1.0f, radius );
   float perspectiveDenominator = ( 1.0f - ssVehicleAnimationDetail ) * 6.0f + 2.0f * ssVehicleAnimationDetail;
   float distanceSquared = projectedRadius / perspectiveDenominator;
   distanceSquared = distanceSquared * distanceSquared;
   Int32 capacity = points0.size();
   Int32 count = tail <= head ? head - tail + 1 : head - tail + capacity + 1;
   Int32 limit = (Int32)( ssVehicleAnimationDetail * 100.0f );
   Int32 cursor = tail;
   if( limit < count ) { cursor += count - limit; count = limit; if( capacity < cursor ) cursor -= capacity; }
   Int32 fade = (Int32)( limit * 0.2f );
   Int32 fadeEnd = count - ( limit - fade );
   float alphaStep = 1.0f / fade;
   float alphaBase = 1.0f - fadeEnd * alphaStep;
   if( alphaBase < 0.0f ) alphaBase = 0.0f;
   surface->setZTest( 2 );
   for( Int32 i = 0; i < count; i++, cursor++ )
   {
      if( cursor == capacity ) cursor = 0;
      if( i == 0 || !( cursor & 7 ) )
      {
         visibility = camera->testVisibility( boxes[ cursor >> 3 ], -1.0f );
         if( visibility == 0x80 )
         {
            Int32 skipped = cursor;
            cursor = ( cursor & ~7 ) + 7;
            if( cursor >= capacity ) cursor = capacity - 1;
            i += cursor - skipped;
            continue;
         }
      }
      Point3F delta = points0[ cursor ] - cameraPoint;
      if( m_dot( delta, delta ) <= distanceSquared )
      {
         camera->pushVisibility( visibility ); pa->setVisibility( visibility ); pa->reset();
         pa->addPoints( 1, &points0[ cursor ] ); pa->addPoints( 1, &points1[ cursor ] );
         pa->addPoints( 1, &points2[ cursor ] ); pa->addPoints( 1, &points3[ cursor ] );
         if( i <= fadeEnd ) surface->setConstantAlpha( i * alphaStep + alphaBase );
         pa->drawPoly( 4, footprintCorners, 0 ); camera->popVisibility();
      }
   }
   surface->setZTest( 1 ); surface->setAlphaSource( GFX_ALPHA_NONE ); surface->setConstantAlpha( 1.0f );
}

//@WRITTEN 0x00490214 Footprints::Image::render
void Footprints::Image::render( TS::RenderContext &rc ) { owner->renderFootprints( rc ); }
