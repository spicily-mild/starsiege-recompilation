//
// ssVehicleRenderImage.cpp -- the original VehicleRenderImage's constructor and material path.
//
#include <aiBayesNet.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <vehicleRenderImage.h>
#include <ssShapeInstance.h>
#include <grdFile.h>
#include <simAction.h>
#include <simTerrain.h>
#include <staticInterior.h>
#include <simPlanet.h>
#include <g_surfac.h>
#include <d_caps.h>

float ssVehicleShadowDetailScale = 1.0f;

static Random sg_randGen;

extern bool  gSSCollisionDetail;

namespace
{
   enum SurfaceLightMasks
   {
      SurfaceLightHighMask = 0x0f00,
      SurfaceLightMiddleMask = 0x00f0,
      SurfaceLightLowMask = 0x000f
   };
   enum CollisionDebugColors
   {
      CollisionBoundsColor = 0xf4,
      CollisionRadiusColor = 0xf6
   };

}

// Literal-valued macros, not const variables: the compiler keeps these in the function's own
// constant pool.
#define SURFACE_LIGHT_HIGH_SCALE     ( 1.0L / SurfaceLightHighMask )
#define SURFACE_LIGHT_MIDDLE_SCALE    ( 1.0L / SurfaceLightMiddleMask )
#define SURFACE_LIGHT_LOW_SCALE       ( 1.0L / SurfaceLightLowMask )
#define GROUND_LIGHT_SAMPLE_WEIGHT    0.2
#define GROUND_LIGHT_HISTORY_WEIGHT   0.8f

// Builds the BaseShadowRenderImage base (the ShadowRenderImage level adds nothing but its vtable
// store), then the class's vtable, the Material and two Vector<int> of block size 5, then the field
// stores in order.
//@WRITTEN 0x00483540 VehicleRenderImage::VehicleRenderImage
VehicleRenderImage::VehicleRenderImage()
   : animationNodeIndicesByDetail( 5 ), additionalAnimationNodeIndicesByDetail( 5 )
{
   itype = Normal;
   groundMaterialEnabled = 0;
   materialOverrideActive = 0;
   resourceManager = 0;
   animationDetailEnabled = 0;
   shapeDetailScale = 1.0f;
   shadowRenderFactor = 1.0f;
   shadowSettings.hiShadowDetail = 2;
   brightness = 1.0f;
}

//@WRITTEN 0x004835cc VehicleRenderImage::setAnimationDetail
void VehicleRenderImage::setAnimationDetail( bool enabled, Int32 detail )
{
   Int32 first = -1;
   Int32 second = -1;
   Int32 firstCount = animationNodeIndicesByDetail.size();
   if( firstCount > detail )
      first = animationNodeIndicesByDetail[ detail ];
   if( additionalAnimationNodeIndicesByDetail.size() > detail )
      second = additionalAnimationNodeIndicesByDetail[ detail ];
   if( animationDetailEnabled = enabled )
   {
      if( first != -1 )
         shapeInstance->findPreviewAnimationCelKey( first, previewAnimationSequenceIndex, 1.0f );
      if( second != -1 )
         shapeInstance->findPreviewAnimationCelKey( second, previewAnimationSequenceIndex, 1.0f );
   }
   else
   {
      if( first != -1 )
         shapeInstance->findPreviewAnimationCelKey( first, previewAnimationSequenceIndex, 0.0f );
      if( second != -1 )
         shapeInstance->findPreviewAnimationCelKey( second, previewAnimationSequenceIndex, 0.0f );
   }
}

//@WRITTEN 0x00483684 VehicleRenderImage::setShadowDetailsA
void VehicleRenderImage::setShadowDetailsA( TS::RenderContext &rc )
{
   if( shapeInstance->getShape().fRadius > 20.0f )
      shadowSettings.shadowDetail = -1;
   else
      BaseShadowRenderImage::setShadowDetailsA( rc );
}

// The detail clamp passes its operands by reference (the compiler picks the larger or smaller one by
// pointer): min answers the second argument only when it is strictly smaller, max the second only
// when the first is strictly smaller.
template <class T> inline const T &minOf( const T &a, const T &b ) { return b < a ? b : a; }
template <class T> inline const T &maxOf( const T &a, const T &b ) { return a < b ? b : a; }

static void drawVehicleRenderBounds( const Box3F &box, TS::RenderContext &rc, Int32 color );

//@WRITTEN 0x004836b4 VehicleRenderImage::render
void VehicleRenderImage::render( TS::RenderContext &rc )
{
   TS::Camera *camera = rc.getCamera();
   camera->pushTransform( transform );
   if( gSSCollisionDetail )
   {
      shapeInstance->setDetailScaleRecursive( 1.0f );
      shapeInstance->pushDetailLevelRecursive();
      shapeInstance->resetDamageMaterialsRecursive( true );
   }
   else if( animationDetailEnabled )
   {
      float maxDetail = shapeInstance->getShape().fDetails.size() - 2.5f;
      int detail = int( ( 1.0f - shadowRenderFactor ) * maxDetail );
      const int lowestDetail = 0;
      detail = maxOf( minOf( detail, int( maxDetail ) ), lowestDetail );
      shapeInstance->setDetailLevel( detail );
      shapeInstance->updateChildDetailLevels( rc, -1, -1 );
   }
   else
   {
      shapeInstance->setDetailScaleRecursive( shapeDetailScale );
      shapeInstance->selectDetailForProjectionRecursive( rc, -1, -1 );
   }

   if( shapeInstance->getDetailLevel() != -1 )
   {
      updateGroundMaterial();
      Vector<ColorF> savedLights( 5 );
      ColorF savedAmbient;
      if( materialOverrideActive )
      {
         savedAmbient = rc.getLights()->getAmbientIntensity();
         rc.getLights()->setAmbientIntensity( surfaceLight );
         rc.getLights()->lightsOff();
         if( rc.getSurface()->getCaps() & GFX_DEVCAP_SUPPORTS_CONST_ALPHA )
            shapeInstance->setAlphaRecursive( true, 0.5f );
      }
      else
      {
         TS::SceneLighting *lights = rc.getLights();
         savedAmbient = lights->getAmbientIntensity();
         ColorF ambient = savedAmbient;
         ambient *= brightness;
         lights->setAmbientIntensity( ambient );
         for( int i = 0; i < lights->size(); i++ )
         {
            TS::Light *light = (*lights)[ i ];
            ColorF color( light->fLight.fRed, light->fLight.fGreen, light->fLight.fBlue );
            savedLights.push_back( color );
            color *= brightness;
            light->setIntensity( color );
         }
      }

      if( shapeInstance->getDetailLevel() != shapeInstance->lastAnimatedDetailLevel )
         shapeInstance->commitDetailLevelAndUpdate();
      setAnimationDetail( animationDetailEnabled, shapeInstance->getDetailLevel() );
      shapeInstance->render( rc );
      if( gSSCollisionDetail )
      {
         shapeInstance->popDetailLevelRecursive();
         shapeInstance->selectSkinMaterialsRecursive();
      }
      if( materialOverrideActive )
      {
         rc.getLights()->setAmbientIntensity( savedAmbient );
         rc.getLights()->lightsOn();
         shapeInstance->setAlphaRecursive( false, 0.5f );
      }
      else
      {
         TS::SceneLighting *lights = rc.getLights();
         lights->setAmbientIntensity( savedAmbient );
         for( int i = 0; i < lights->size() && i < savedLights.size(); i++ )
            (*lights)[ i ]->setIntensity( savedLights[ i ] );
      }
      rc.getCamera()->popTransform();
      if( !materialOverrideActive && castShadow && SimPlanet::shadows && ssVehicleShadowDetailScale > 0.0001f )
      {
         shape = shapeInstance;
         shadowDetailScale = ssVehicleShadowDetailScale;
         currentDetail = shapeInstance->getDetailLevel();
         projectionMask = SimTerrainObjectType | StaticInterior::ObjectType;
         drawShadow( rc );
      }
   }
   else
      rc.getCamera()->popTransform();

   if( gSSCollisionDetail )
   {
      rc.getSurface()->setFillColor( CollisionBoundsColor );
      drawVehicleRenderBounds( collisionBounds, rc, CollisionBoundsColor );
      Point3F radius( collisionRadius, collisionRadius, collisionRadius );
      Point3F center;
      m_mul( collisionCenter, transform, &center );
      Box3F bounds;   // not the normalising constructor: the original code stores centre -/+ radius as they come
      bounds.fMin = center - radius;
      bounds.fMax = center + radius;
      drawVehicleRenderBounds( bounds, rc, CollisionRadiusColor );
   }
}

// (nothing refers to it): one 3D line between two points, in the given colour, through the render context's point array.
//@WRITTEN 0x00483e10 drawVehicleRenderLine
static void drawVehicleRenderLine( const Point3F *ends, TS::RenderContext &rc, Int32 color )
{
   rc.getSurface()->setFillColor( color );
   TS::PointArray *points = rc.getPointArray();
   Point3F line[ 2 ];
   line[ 0 ].set( ends[ 0 ].x, ends[ 0 ].y, ends[ 0 ].z );
   line[ 1 ].set( ends[ 1 ].x, ends[ 1 ].y, ends[ 1 ].z );
   points->reset();
   Int32 first = points->addPoints( 2, line );
   points->drawLine( first, first + 1, color );
}

//@WRITTEN 0x00483ed4 drawVehicleRenderBounds
static void drawVehicleRenderBounds( const Box3F &box, TS::RenderContext &rc, Int32 color )
{
   rc.getSurface()->setFillColor( color );
   TS::PointArray *points = rc.getPointArray();
   Point3F corners[ 8 ];
   corners[ 0 ].set( box.fMin.x, box.fMin.y, box.fMin.z );
   corners[ 1 ].set( box.fMin.x, box.fMax.y, box.fMin.z );
   corners[ 2 ].set( box.fMin.x, box.fMax.y, box.fMax.z );
   corners[ 3 ].set( box.fMin.x, box.fMin.y, box.fMax.z );
   corners[ 4 ].set( box.fMax.x, box.fMin.y, box.fMin.z );
   corners[ 5 ].set( box.fMax.x, box.fMax.y, box.fMin.z );
   corners[ 6 ].set( box.fMax.x, box.fMax.y, box.fMax.z );
   corners[ 7 ].set( box.fMax.x, box.fMin.y, box.fMax.z );
   points->reset();
   Int32 first = points->addPoints( 8, corners );
   points->drawLine( first, first + 1, color );
   points->drawLine( first + 1, first + 2, color );
   points->drawLine( first + 2, first + 3, color );
   points->drawLine( first + 3, first, color );
   points->drawLine( first + 4, first + 5, color );
   points->drawLine( first + 5, first + 6, color );
   points->drawLine( first + 6, first + 7, color );
   points->drawLine( first + 7, first + 4, color );
   points->drawLine( first, first + 4, color );
   points->drawLine( first + 1, first + 5, color );
   points->drawLine( first + 2, first + 6, color );
   points->drawLine( first + 3, first + 7, color );
}

//@WRITTEN 0x0048416c VehicleRenderImage::clearMaterialOverrideActive
void VehicleRenderImage::clearMaterialOverrideActive()
{
   materialOverrideActive = 0;
}

//=============================================================================================
//
// It transforms the shape center to world space, lifts the near endpoint by the shape radius,
// casts a 100-unit ray downward through the supplied SimContainer, and writes a sampled ground
// light level through `out`. GridFile::getMaterial is only the gate; the packed word
// comes from GridFile::getLighting. `SimCollisionInfo` and `SimContainerQuery` are the
// engine types; the collision info is constructed after the early exits.
//
// The constant pool carries a third float width: the three scale constants are 80-bit x87 long
// doubles (loaded as TBYTEs, padded to a 12-byte stride), while the four luminance constants are
// plain floats. The long doubles are 16/15 scaled by 2^-12, 2^-8 and 2^-4, i.e. 1/0xf00, 1/0xf0 and
// 1/0xf: the reciprocals that normalise the three nibbles of a 4-4-4 packed colour word.
//
// The luminance pairing is not the textbook one: 0.299 multiplies the HIGH nibble, 0.587 the LOW nibble
// and 0.114 the middle one. Either the packed word is R:B:G high-to-low, or G and B are transposed.
//
// The store and reload IS LOAD-BEARING.  The sum is rounded to single
// precision on the way out and reloaded before the 2.0f multiply, so it is TWO statements and not
// one expression: at x87 extended precision they differ.
//
//@WRITTEN 0x00484174 sampleGroundLightLevel
bool sampleGroundLightLevel( float *out, const TMat3F *transform,
                               TS::ShapeInstance *shapeInstance, SimContainer *container )
{
   // The early exits precede the original SimCollisionInfo construction.
   if( !container || !shapeInstance )
      return false;

   SimCollisionInfo collisionInfo;
   SimContainerQuery query;
   Point3F worldProbePoint;
   UInt16 lightWord;
   bool haveLight;

   query.id = -1;
   query.type = -1;
   query.mask = SimTerrainObjectType | StaticInterior::ObjectType;

   // The shape's center is the point to transform, and its radius the lift.
   m_mul( shapeInstance->getShape().fCenter, *transform, &worldProbePoint );

   query.box.fMin = worldProbePoint;
   query.box.fMin.z += shapeInstance->getShape().fRadius;

   query.box.fMax = worldProbePoint;
   query.box.fMax.z -= SS_AI_PROBE_DEPTH;

   if( container->findLOS( query, &collisionInfo, SimCollisionImageQuery::Normal ) )
   {

      haveLight = false;
      if( collisionInfo.object->getType() & SimTerrainObjectType )
      {
         SimTerrain *terrain = (SimTerrain *) collisionInfo.object;
         if( terrain->getGridFile()->getMaterial( *(Point2F *) &collisionInfo.surfaces[ 0 ].position ) )
         {
            terrain->getGridFile()->getLighting( *(Point2F *) &collisionInfo.surfaces[ 0 ].position, lightWord );
            haveLight = true;
         }
      }
      else if( collisionInfo.object->getType() & StaticInterior::ObjectType )
      {
         *out = SS_AI_ONE;
         return true;
      }

      if( haveLight )
      {
         // The three nibbles go through the by-value constructor arguments.
         Point3F colour( (float) ( SS_AI_NIBBLE_HI_SCALE * ( lightWord & 0x0f00 ) ),
                         (float) ( SS_AI_NIBBLE_MID_SCALE * ( lightWord & 0x00f0 ) ),
                         (float) ( SS_AI_NIBBLE_LO_SCALE * ( lightWord & 0x000f ) ) );

         // The original pairing: 0.299 on the HIGH nibble, 0.587 on the LOW one, 0.114 on
         // the middle one.  Not reordered.  See the header.
         *out = SS_AI_LUM_R * colour.x
              + SS_AI_LUM_G * colour.z
              + SS_AI_LUM_B * colour.y;

         // Reloaded from memory, so the sum is rounded to single precision first.
         *out = *out * SS_AI_LUM_GAIN;

         return true;
      }
   }

   return false;
}

// One `materialIndex` serves both arms (the terrain's byte index widened into it); the interior
// arm indexes its list with operator[], as darkstar's grdRender does.
//@WRITTEN 0x0048441c VehicleRenderImage::updateGroundMaterial
void VehicleRenderImage::updateGroundMaterial()
{
   const bool hadOverride = materialOverrideActive;
   materialOverrideActive = 0;

   if( groundMaterialEnabled )
   {
      SimCollisionInfo collision;
      SimContainerQuery query;

      query.id = -1;
      query.type = -1;
      query.mask = SimTerrainObjectType | StaticInterior::ObjectType; // original terrain + StaticInterior mask 0x2002
      const TS::Shape &shape = shapeInstance->getShape();
      Point3F worldCenter;
      m_mul( shape.fCenter, transform, &worldCenter );
      query.box.fMin = worldCenter;
      query.box.fMax = worldCenter;
      query.box.fMax.z -= SS_AI_PROBE_DEPTH;

      if( root->findLOS( query, &collision, SimCollisionImageQuery::Normal ) )
      {
         const TS::Material *material = 0;
         UInt16 lightWord;
         Int32 materialIndex = 0;

         if( collision.object->getType() & SimTerrainObjectType )
         {
            SimTerrain *terrain = (SimTerrain *) collision.object;
            GridBlock::Material *gridMaterial = terrain->getGridFile()->getMaterial( *(Point2F *) &collision.surfaces[ 0 ].position );
            if( gridMaterial )
            {
               materialIndex = gridMaterial->index;
               material = &terrain->getGridFile()->getMaterialList()->getMaterial( materialIndex );
               terrain->getGridFile()->getLighting( *(Point2F *) &collision.surfaces[ 0 ].position, lightWord );
            }
         }
         else if( collision.object->getType() & StaticInterior::ObjectType )
         {
            StaticInterior *interior = (StaticInterior *) collision.object;
            if( interior )
            {
               if( interior->getInstance()->getSurfaceInfo( collision.surfaces[ 0 ], &lightWord ) )
               {
                  materialIndex = collision.surfaces[ 0 ].material;
                  material = &( *interior->getInstance()->getMaterialList() )[ materialIndex ];
               }
            }
         }

         if( material )
            materialOverrideActive = setMaterialIfChanged( material, hadOverride );

         if( materialOverrideActive )
         {
            surfaceLight.red = (float) ( SURFACE_LIGHT_HIGH_SCALE * (lightWord & SurfaceLightHighMask) );
            surfaceLight.green = (float) ( SURFACE_LIGHT_MIDDLE_SCALE * (lightWord & SurfaceLightMiddleMask) );
            surfaceLight.blue = (float) ( SURFACE_LIGHT_LOW_SCALE * (lightWord & SurfaceLightLowMask) );
         }
      }
   }
   else
   {
      float lightLevel;
      if( sampleGroundLightLevel( &lightLevel, &transform, shapeInstance, root ) )
         brightness = GROUND_LIGHT_SAMPLE_WEIGHT * lightLevel +
                      GROUND_LIGHT_HISTORY_WEIGHT * brightness;
   }

   if( !materialOverrideActive && hadOverride )
      resetMaterialList();
}

//@WRITTEN 0x00484754 VehicleRenderImage::setMaterialIfChanged
bool VehicleRenderImage::setMaterialIfChanged( const TS::Material *source,
                                                  bool compareNames )
{
   if( compareNames && strcmp( source->fParams.fMapFile,
                               currentMaterial.fParams.fMapFile ) == 0 )
      return true;

   currentMaterial = *source;
   currentMaterial.fParams.fFlags &= ~TS::Material::ShadingFlags;
   currentMaterial.fParams.fFlags |= TS::Material::ShadingFlat;
   shapeInstance->rebuildMaterialListForShape( &currentMaterial,
                                                resourceManager );
   return true;
}

//@WRITTEN 0x004847c8 VehicleRenderImage::resetMaterialList
void VehicleRenderImage::resetMaterialList()
{
   shapeInstance->rebuildMaterialListForShape( 0, 0 );
   materialOverrideActive = 0;
}

//@WRITTEN 0x004847e4 VehicleRenderImage::getUnknownPolys
void VehicleRenderImage::getUnknownPolys( SimContainer *container )
{
   if( container->getType() & StaticInterior::ObjectType )
      getItrPolys( static_cast<SimInteriorShape *>( container ) );
}
