// Original SmokePuff dependency; allocation awaits native Projectile integration.
// Compiled differentials cover lifecycle, onAdd, and resource-loading render paths.
// Base/world/resource/shape API internals remain separate acceptance boundaries.
#include <grdFile.h>
#include <smokePuff.h>
#include <simGame.h>
#include <simPreLoadManager.h>
#include <simExplosion.h>
#include <simTagDictionary.h>
#include <g_surfac.h>
#include <ssTags.h>

static Random ssSmokePuffRandom;

static const float kSmokePuffSequenceTimeScale = 1.0f;
static const float kSmokePuffRenderDistance = 10.0f;
static const UInt32 kSmokePuffTypeBit = 0x40000000u; // the constructor sets this bit in the object type
// Preserve Borland's single-precision literal operands while naming their meaning.
#define SS_SMOKE_PUFF_RANDOM_UNIT_SCALE 2.3283064e-10f // 2^-32
#define SS_SMOKE_PUFF_FULL_TURN ((float)( 2.0 * M_PI ))

//@WRITTEN 0x004505cc SmokePuff::SmokePuff
SmokePuff::SmokePuff( const Point3F &position,
                                        const Point3F &velocity )
   : SimMovement(), spawnPosition( position ), launchVelocity( velocity ),
     shapeResource(),
     renderImage()
{
   type |= kSmokePuffTypeBit;
   renderImage.shape = 0;
   renderImage.thread = 0;
   renderImage.itype = SimRenderImage::Translucent;
   hasRendered = 0;
}

//@WRITTEN 0x004506a8 SmokePuff::~SmokePuff
SmokePuff::~SmokePuff()
{
   // These are the render image's two owned shape instances; the shape resource unlocks itself after
   // this body, before the SimMovement destructor.
   if( renderImage.translucentShape )
      delete renderImage.translucentShape;
   if( renderImage.nonTranslucentShape )
      delete renderImage.nonTranslucentShape;
}

//@WRITTEN 0x00450724 SmokePuff::update
void SmokePuff::update()
{
   const float dt = getManager()->getCurrentTime() - lastUpdateTime;
   setTimeSlice( dt );
   TMat3F next;
   updateMovement( &next );
   setPosition( next, true );
   if( hasRendered )
      renderImage.thread->AdvanceTime( dt );
   // manager time after movement/animation calls.
   lastUpdateTime = getManager()->getCurrentTime();
}

//@WRITTEN 0x004507bc SmokePuff::buildContainerBox
void SmokePuff::buildContainerBox( const TMat3F &mat, Box3F *box )
{
   // source is a TMat3F; copy its position, then grow the box by a unit Point3F each side.
   box->fMin = mat.p;
   box->fMax = mat.p;
   box->fMin -= Point3F( 1.0f, 1.0f, 1.0f );
   box->fMax += Point3F( 1.0f, 1.0f, 1.0f );
}

//@WRITTEN 0x00450854 smokePuffLoadShapeAndThread
static void smokePuffLoadShapeAndThread( SmokePuff *puff, Int32 tag,
                                           TSShapeInstance **shapeOut,
                                           TSShapeInstance::Thread **threadOut )
{
   ResourceManager *resourceManager = SimResource::get( puff->getManager() );
   const char *shapeName = SimTagDictionary::getString( puff->getManager(), tag );
   puff->shapeResource = resourceManager->load( shapeName, true );

   *shapeOut = new TS::ShapeInstance( puff->shapeResource, *resourceManager );
   *threadOut = (*shapeOut)->CreateThread();
   // The time scale is the sequence duration over a constant; SetPosition then gets a separate literal zero.
   (*threadOut)->setTimeScale( (*threadOut)->getSequence().fDuration / kSmokePuffSequenceTimeScale );
   (*threadOut)->SetPosition( 0.0f );
   (*shapeOut)->animateRoot();
}

//@WRITTEN 0x0045092c SmokePuff::onAdd
bool SmokePuff::onAdd()
{
   if( !SimNetObject::onAdd() )
      return false;

   addToSet( 0x0c );
   SimContainer *rootType = 0;                   // the template's type-tag argument
   SimContainer *root = findObject( getManager(), SimRootContainerId, rootType );
   root->addObject( this );

   birthTime = getManager()->getCurrentTime();
   lastUpdateTime = getManager()->getCurrentTime();
   setMass( 0.001f );

   TMat3F transform( EulerF( 0.0f, 0.0f, 0.0f ), spawnPosition );
   setPosition( transform, true );
   setLinearVelocity( launchVelocity );

   addForce( 1, Point3F( 0.0f, 0.0f, 4.905f ), false );

   const UInt32 randomValue = ssSmokePuffRandom.getInt();
   // /5d multiply the unsigned integer by two single precision constants.
   renderImage.setAxisSpin( (float)( (double) randomValue * SS_SMOKE_PUFF_RANDOM_UNIT_SCALE * SS_SMOKE_PUFF_FULL_TURN ) );
   return true;
}

// The render-query half of processQuery, a separate function; processQuery calls it and returns its result.
//@WRITTEN 0x00450a88 smokePuffAddRenderImage
static bool smokePuffAddRenderImage( SmokePuff *puff, SimRenderQueryImage *renderQuery )
{
   TSRenderContext *renderContext = renderQuery->renderContext;
   GFXSurface *surface = renderContext->getSurface();
   const bool translucent = ( surface->getCaps() & 1 ) != 0 ||
      SimExplosion::SoftwareTranslucency;

   if( !puff->hasRendered || translucent != puff->renderImage.drawTranslucent )
   {
      if( translucent && !puff->renderImage.translucentShape )
         smokePuffLoadShapeAndThread( puff, IDDTS_SMOKE_TR_T,
                                        &puff->renderImage.translucentShape,
                                        &puff->renderImage.translucentThread );
      else if( !translucent && !puff->renderImage.nonTranslucentShape )
         smokePuffLoadShapeAndThread( puff, IDDTS_SMOKE_TR,
                                        &puff->renderImage.nonTranslucentShape,
                                        &puff->renderImage.nonTranslucentThread );
      puff->renderImage.setTranslucent( translucent );
      puff->hasRendered = 1;
   }

   puff->renderImage.transform.p = puff->getLinearPosition();
   puff->renderImage.faceCamera( *renderContext, true );
   puff->renderImage.setSortValue( renderContext->getCamera() );
   if( !( puff->renderImage.findCameraDistance( renderContext->getCamera() ) >= kSmokePuffRenderDistance ) ) // original JC also rejects unordered
      return false;
   renderQuery->image[ renderQuery->count++ ] = &puff->renderImage;
   return true;
}

// Preloads two shapes named by tag, each with delay = false. Its one caller is PreLoadExplosionTables below.
//@WRITTEN 0x00450b9c preLoadCoreShapes
void preLoadCoreShapes( SimPreLoadManager *plm )
{
   plm->preLoadTSShape( SimTagDictionary::getString( IDDTS_SMOKE_TR ), false );
   plm->preLoadTSShape( SimTagDictionary::getString( IDDTS_SMOKE_TR_T ), false );
}

//@WRITTEN 0x00450bcc SmokePuff::processEvent
bool SmokePuff::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimTimerEventType:
      {
         const float age = getManager()->getCurrentTime() - birthTime;
         if( age >= kSmokePuffSequenceTimeScale )
            deleteObject();
         else
            update();
         break;
      }
      default:
         return SimObject::processEvent( event );
   }
   return true;
}

//@WRITTEN 0x00450c18 SmokePuff::processQuery
bool SmokePuff::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return smokePuffAddRenderImage( this, static_cast<SimRenderQueryImage *>( query ) );
   }
   return SimObject::processQuery( query );
}
