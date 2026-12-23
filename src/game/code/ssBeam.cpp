#define SS_TS_CAMERA_GETTOS_REV1
#include <grdFile.h>
#include <ssSubsystemQueries.h>     // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <g_surfac.h>
#include <esBeam.h>
#include <esfObjectTypes.h>
#include <projectile.h>

static const TS::VertexIndexPair ssBeamTriangles[2][3] =
   { {{3,3},{2,2},{1,1}}, {{1,1},{0,0},{3,3}} };
static const Point2F ssBeamTextureCoordinates[4] =
   { Point2F(0.0f,0.0f), Point2F(0.0f,1.0f), Point2F(1.0f,1.0f), Point2F(1.0f,0.0f) };

#include <ssProjectile.h>
#include <simGame.h>
#include <ssVehicleParts.h>
#include <simTerrain.h>
#include <staticBase.h>

//@WRITTEN 0x004893fc ESBeamRenderImage::render
void ESBeamRenderImage::render(TS::RenderContext &context)
{
   Point3F b, d, c, a;
   a = farEdge;
   a *= tailFraction;
   b = nearEdge;
   b *= 1.0f - tailFraction;
   b += a;
   a = b;
   b *= -1.0f;
   b += tailPoint;
   a += tailPoint;
   c = farEdge;
   c *= headFraction;
   d = nearEdge;
   d *= 1.0f - headFraction;
   d += c;
   c = d;
   d *= -1.0f;
   d += headPoint;
   c += headPoint;

   TS::PointArray *points = context.getPointArray();
   GFXSurface *surface = context.getSurface();
   points->reset();
   points->addPoint(b);
   points->addPoint(d);
   points->addPoint(c);
   points->addPoint(a);

   const UInt32 materialType = material.fParams.fFlags & TS::Material::MatFlags;   // unused; the original code still stores it
   const UInt32 textureFlags = material.fParams.fFlags & TS::Material::TextureFlags;
   if( textured )
   {
      if( textureFlags & TS::Material::TextureTransparent ) surface->setTransparency(true);
      else surface->setTransparency(false);
      if( textureFlags & TS::Material::TextureTranslucent ) surface->setAlphaSource(GFX_ALPHA_TEXTURE);
      else surface->setAlphaSource(GFX_ALPHA_NONE);
      points->useTextures(ssBeamTextureCoordinates);
      points->useTextures(true);
      surface->setTexturePerspective(true);
      surface->setTextureMap(material.getTextureMap());
      surface->setFillMode(GFX_FILL_TEXTURE);
   }
   else
   {
      points->useTextures(false);
      surface->setFillMode(GFX_FILL_CONSTANT);
      if( translucent )
      {
         surface->setAlphaSource(GFX_ALPHA_CONSTANT);
         surface->setConstantAlpha(opacity);
      }
      else
         surface->setAlphaSource(GFX_ALPHA_NONE);
      surface->setFillColor(fillColor);
      surface->setTransparency(false);
   }
   points->useBackFaceTest(false);
   if( textureFlags & 0x2000 )
      surface->setShadeSource(GFX_SHADE_NONE);
   else
   {
      surface->setShadeSource(GFX_SHADE_CONSTANT);
      surface->setConstantShade(1.0f);
   }
   points->useIntensities(false);
   points->drawPoly(3,ssBeamTriangles[0],0);
   points->drawPoly(3,ssBeamTriangles[1],0);
   drawnTranslucent = translucent;
   surface->setAlphaSource(GFX_ALPHA_NONE);
}

//@ 0x00489d98
void ESBeamRenderImage::setSortValue(TS::Camera *)
{
   if( itype != Translucent )
   {
      sortValue = 0;
      return;
   }
   sortValue = 1.0f;
}

// Stack parameters are in source order, pushed left to right by Borland:
//@WRITTEN 0x00489dac ESBeam::ESBeam
ESBeam::ESBeam( Int32 projectileDefinitionId, Int32 sourceId,
                                       const Point3F &localPoint, const Point3F &direction,
                                       const Point3F &axis, SimObject *targetObject )
   : SimContainer(), random( 33655 ), unusedList( 5 )
{
   initializeFields();
   definitionId = projectileDefinitionId;
   shooterId = sourceId;
   mountPoint = localPoint;
   aimDirection = direction;
   ribbonAxis = axis;
   target = targetObject;
   if( target )
      deleteNotify( target );
   pendingAdd = 1;
}


//@WRITTEN 0x00489e74 ESBeam::ESBeam
ESBeam::ESBeam()
   : SimContainer(), random(33655), unusedList(5)
{
   initializeFields();
}

//@WRITTEN 0x00489eb0 ESBeam::~ESBeam
ESBeam::~ESBeam()
{
   delete [] segments;
}

//@WRITTEN 0x00489f08 ESBeam::initializeFields
void ESBeam::initializeFields()
{
   definitionId = -1; definition = 0; shooterId = -1;
   mountPoint.set(0,0,0); ribbonAxis.set(0,0,0); aimDirection.set(0,0,0);
   firstSegmentEnd.set(0,0,0); aimPoint.set(0,0,0);
   target = 0; targetIsVehicle = 0;
   completedLength = 0; headLength = 0; tailLength = 0; endLength = 0; headIndex = 0; tailIndex = 0; segmentCount = 0; jitterSeed = 0;
   // Original leaves the Random, vector, padding and +52c untouched.
   widthSlope = 0; baseWidth = 0; finished = 0; damageScale = 1.0f; lastUpdateTime = 0; segments = 0;
   fillColor = 0; textured = 0; materialFlags = 0; unreadScale = 1.0f; translucentSurface = 0; shooter = 0;
   pendingAdd = 0; expired = 0; imagesBuilt = 0;
   type = 0x400000;
   endMessagePosted = 0;
   netFlags.set(Ghostable); // original OR +4c,0x100; preserve other base flags.
}

// Registration still requires the runtime-definition producer and shared helper linkage.
//@WRITTEN 0x0048a064 ESBeam::resolveDefinition
void ESBeam::resolveDefinition()
{
   if( !definition )
      definition = findProjectileDefinitionRecord(definitionId);
   if( manager != SimGame::get()->getManager(SimGame::SERVER) )
   {
      if( definition->hasTexture )
      {
         materialFlags = 0x103;
         textured = 1;
         return;
      }
      textured = 0;
   }
}

Random ssBeamRandom;
class SSBeamAimQueryDraft : public SimQuery {
public:
   TMat3F tmat;
   Point3F velocity;
   Point3F angularVelocity;
   Point3F aimOffset;
   SSBeamAimQueryDraft() { type = 0x495; }
};

//@WRITTEN 0x0048a0c4 ESBeam::allocateSegments
void ESBeam::allocateSegments()
{
   if( definition->segmentFc >= definition->range )
      segmentCount = 1;
   else
      segmentCount = (Int32)(ceil((double)(definition->beamLength / definition->segmentFc)) + 1.0f);
   segments = new ESBeamRenderImage[segmentCount];
   for( Int32 i = 0; i < segmentCount; ++i ) {
      segments[i].tailPoint.set(0,0,0);
      segments[i].headPoint.set(0,0,0);
      segments[i].segmentOrigin.set(0,0,0);
      segments[i].segmentDirection.set(0,0,0);
   }
   if( manager == SimGame::get()->getManager(SimGame::SERVER) ) {
      shooter = ((SimGroup*)manager)->findObject(shooterId);
      if( shooter ) deleteNotify(shooter);
   }
   Point3F origin;
   if( shooter ) {
      SimObjectTransformQuery query;
      if( shooter->processQuery(&query) )
         m_mul(mountPoint, query.tmat, &origin);
      else origin = mountPoint;
   } else origin = mountPoint;
   if( manager == SimGame::get()->getManager(SimGame::SERVER) ) {
      firstSegmentEnd = aimDirection;
      firstSegmentEnd *= definition->segmentFc;
      firstSegmentEnd += origin;
      SimContainer *root = 0;
      root = findObject(manager, SimRootContainerId, root);
      if( root ) root->addObject(this);
   } else {
      for( Int32 i = 0; i < segmentCount; ++i ) {
         segments[i].textured = textured;
         segments[i].opacity = definition->beamOpacity;
      }
      baseWidth = definition->startWidth;
      widthSlope = (definition->endWidth - definition->startWidth) / definition->range;
      SimContainer *root = 0;
      root = findObject(manager, SimRootContainerId, root);
      if( root ) root->addObject(this);
   }
   if( !(definition->turnRate >= 1.0f) ) {
      if( definition->isGuided && target ) {
         targetIsVehicle = (target->getType() & SimVehicleObjectType) != 0;
         if( !targetIsVehicle ) {
            SSBeamAimQueryDraft query;
            if( target->processQuery(&query) ) {
               aimPoint = query.tmat.p;
               Point3F rotated;
               m_mul(query.aimOffset, (RMat3F)query.tmat, &rotated);
               aimPoint += rotated;
            } else {
               aimPoint = aimDirection;
               aimPoint *= definition->range - definition->segmentFc;
               aimPoint += firstSegmentEnd;
            }
         }
      } else {
         aimPoint = aimDirection;
         aimPoint *= definition->range - definition->segmentFc;
         aimPoint += firstSegmentEnd;
      }
   }
   if( definition->turnJitter > 0.0f ) {
      if( manager == SimGame::get()->getManager(SimGame::SERVER) )
         jitterSeed = ssBeamRandom.getInt();
      random.setSeed(jitterSeed);
   }
   completedLength = 0; headIndex = -1; tailIndex = 0; headLength = 0;
   tailLength = -definition->beamLength;
   stepSegment(&origin, &aimDirection, 0.0f);
   if( manager == SimGame::get()->getManager(SimGame::SERVER) )
      segments[0].segmentDirection = aimDirection;
   else {
      segments[0].segmentDirection = firstSegmentEnd;
      segments[0].segmentDirection -= segments[0].segmentOrigin;
      segments[0].segmentDirection *= 1.0f / definition->segmentFc;
   }
}

//@WRITTEN 0x0048a768 ESBeam::stepSegment
void ESBeam::stepSegment(const Point3F *origin,const Point3F *input,float value)
{
   headIndex = (headIndex + 1) % segmentCount;
   Point3F direction = *input;
   if( !(definition->turnRate >= 1.0f) ) {
      if( definition->isGuided && targetIsVehicle && target ) {
         SSBeamAimQueryDraft query;
         if( target->processQuery(&query) ) {
            aimPoint = query.tmat.p;
            Point3F rotated;
            m_mul(query.aimOffset,(RMat3F)query.tmat,&rotated);
            aimPoint += rotated;
         }
      }
      direction = aimPoint;
      direction -= *origin;
      float squared = m_dot(direction,direction);
      if( squared > 0.01f )
         direction *= 1.0f / m_sqrt(squared);
      else direction.set(0,0,1);
      float alignment = m_dot(direction,*input);
      if( !(alignment >= definition->turnRate) ) {
         float ratio = (definition->turnRate - alignment) / (1.0 - alignment);
         Point3F previous = *input;
         previous *= ratio;
         direction *= 1.0f - ratio;
         direction += previous;
         squared = m_dot(direction,direction);
         if( squared > 0.01f )
            direction *= 1.0f / m_sqrt(squared);
         else direction.set(0,0,1);
      }
      if( definition->turnJitter > 0.0f ) {
         direction.x += random.getFloat(-definition->turnJitter,definition->turnJitter);
         direction.y += random.getFloat(-definition->turnJitter,definition->turnJitter);
         direction.z += random.getFloat(-definition->turnJitter,definition->turnJitter);
         squared = m_dot(direction,direction);
         if( squared > 0.01f )
            direction *= 1.0f / m_sqrt(squared);
         else direction.set(0,0,1);
      }
   }
   segments[headIndex].segmentDirection = direction;
   segments[headIndex].segmentOrigin = *origin;
   segments[headIndex].tailPoint = *origin;
   segments[headIndex].headPoint = *origin;
   segments[headIndex].startDistance = value;
   if( manager != SimGame::get()->getManager(SimGame::SERVER) ) {
      segments[headIndex].tailFraction = segments[headIndex].headFraction = 0.0f;
      segments[headIndex].nearEdgeBuilt = 0;
      segments[headIndex].farEdgeBuilt = 0;
   }
}

//@WRITTEN 0x0048ad50 ESBeam::advanceTail
void ESBeam::advanceTail()
{
   tailIndex = (tailIndex + 1) % segmentCount;
}

//@WRITTEN 0x0048ad68 ESBeam::transform
void ESBeam::transform(float elapsed)
{
   const float travelled = elapsed * definition->muzzleSpeed;
   tailLength += travelled;
   if( tailIndex == headIndex && tailLength > headLength ) tailLength = headLength;
   while( tailLength > definition->segmentFc ) {
      tailLength -= definition->segmentFc;
      advanceTail();
      if( tailIndex == headIndex && tailLength > headLength ) { tailLength = headLength; break; }
   }
   updateTailPoint();
   if( !finished ) {
      SimContainerQuery query; // original leaves type/detail uninitialized
      SimCollisionInfo info;
      SimContainer *root = 0;
      root = findObject(manager, SimRootContainerId, root);
      query.id = shooterId;
      if( definition->setsTargetTypeBit )
         query.mask = gProjectileSweepMaskGround;
      else
         query.mask = gProjectileSweepMask;
      query.box.fMin = segments[headIndex].headPoint;
      headLength += travelled;
      if( completedLength + headLength >= definition->range ) headLength = definition->range - completedLength;
      for(;;) {
         updateHeadPoint();
         query.box.fMax = segments[headIndex].headPoint;
         if( root->findLOS(query,&info,SimCollisionImageQuery::High) ) {
            finished = 1;
            info.surfaces[0].transform(info.surfaces.tWorld);
            info.surfaces.tWorld.identity();
            headLength = m_distf(info.surfaces[0].position,segments[headIndex].segmentOrigin);
            headLength = min(headLength,definition->segmentFc);
            endLength = headLength + completedLength;
            updateHeadPoint();
            break;
         }
         if( !(headLength >= definition->segmentFc) ) break;
         query.box.fMin = segments[headIndex].headPoint;
         headLength -= definition->segmentFc;
         completedLength += definition->segmentFc;
         if( manager == SimGame::get()->getManager(SimGame::SERVER)
             || completedLength != definition->segmentFc )
            stepSegment(&segments[headIndex].headPoint,&segments[headIndex].segmentDirection,completedLength);
         else
            stepSegment(&segments[headIndex].headPoint,&aimDirection,completedLength);
      }
      if( completedLength + headLength >= definition->range ) {
         finished = 1;
         endLength = definition->range;
      }
      if( finished ) {
         if( info.object ) applyImpact(&info);
         // Original pool48b3c4 is float bytes0c022b3e, exactly0.167f.
         const float at = manager->getCurrentTime() + 0.167f + (completedLength + headLength) / definition->muzzleSpeed;
         SimMessageEvent::post(this, at, MessageExpire);
         if( manager == SimGame::get()->getManager(SimGame::SERVER) )
            removeFromSet(SimTimerSetId);
      }
   }
   Box3F bounds;
   bounds.fMin = segments[tailIndex].tailPoint;
   bounds.fMin.setMin(segments[headIndex].headPoint);
   bounds.fMax = segments[headIndex].headPoint;
   bounds.fMax.setMax(segments[tailIndex].tailPoint);
   setBoundingBox(bounds);
}

//@WRITTEN 0x0048b3c8 ESBeam::updateHeadPoint
void ESBeam::updateHeadPoint()
{
   const float distance = min(headLength, definition->segmentFc);
   segments[headIndex].headPoint = segments[headIndex].segmentDirection;
   segments[headIndex].headPoint *= distance;
   segments[headIndex].headPoint += segments[headIndex].segmentOrigin;
   if( manager != SimGame::get()->getManager(SimGame::SERVER) )
      segments[headIndex].headFraction = distance / definition->segmentFc;
}
//@WRITTEN 0x0048b4d0 ESBeam::updateTailPoint
void ESBeam::updateTailPoint()
{
   float distance = min(tailLength, definition->segmentFc);
   distance = max(distance, 0.0f);
   segments[tailIndex].tailPoint = segments[tailIndex].segmentDirection;
   segments[tailIndex].tailPoint *= distance;
   segments[tailIndex].tailPoint += segments[tailIndex].segmentOrigin;
   if( manager != SimGame::get()->getManager(SimGame::SERVER) )
      segments[tailIndex].tailFraction = distance / definition->segmentFc;
}

// projectile.cpp: the shield record's strength fraction (the call applyImpact makes).

//@WRITTEN 0x0048b5f8 ESBeam::updateAttachedImage
void ESBeam::updateAttachedImage()
{
   if( shooter ) {
      if( shooter->getType().mask() & ( SSVehicleLikeObjectTypes | StaticShape::TurretTypeMask ) )
         m_mul(mountPoint,static_cast<SimMovement*>(shooter)->getTransform(),&segments[0].segmentOrigin);
      else segments[0].segmentOrigin = mountPoint;
   }
   segments[0].segmentDirection = firstSegmentEnd;
   segments[0].segmentDirection -= segments[0].segmentOrigin;
   segments[0].segmentDirection *= 1.0f / definition->segmentFc;
   segments[0].tailPoint = segments[0].segmentOrigin;
}

//@WRITTEN 0x0048b6fc ESBeam::applyImpact
void ESBeam::applyImpact(SimCollisionInfo *info)
{
   bool debris = false;
   Int32 effect = definition->impactEffect;
   SimObject *hit = info->object;
   if( (UInt32)hit->getType() & SimTerrainObjectType )
      effect = definition->terrainImpactEffect;
   else if( manager == SimGame::get()->getManager(SimGame::SERVER) ) {
      // Original calls fabs(double), with a real double store before the call.
      float fraction = fabs((double)(definition->range - endLength)) * damageScale / definition->range;
      SimDamageEvent event;
      event.damageType = SimDamageEvent::General;
      event.projectileId = definitionId;
      event.damageValue = fraction * definition->damageMax + (1.0f - fraction) * definition->damageMin;
      event.collisionInfo = info;
      event.origin = shooterId;
      event.mv = segments[headIndex].segmentDirection;
      event.mv *= 1.0f + definition->impulse;
      // hv/time and other constructor-unwritten bytes are intentionally untouched.
      if( shooter ) {
         if( (UInt32)shooter->getType() & SimVehicleObjectType )
            event.team = ((Vehicle*)shooter)->team;
         if( (UInt32)shooter->getType() & StaticShape::TurretTypeMask )
            event.team = ((StaticShape*)shooter)->teamMask;
      }
      hit->processEvent(&event);
   } else if( (UInt32)hit->getType() & SimVehicleObjectType ) {
      if( ( &((Vehicle*)hit)->shieldRecord )->fraction() > 0.0f ) // beam pool48b958 is00000000
         effect = definition->shieldImpactEffect;
      else debris = true;
   }
   if( manager != SimGame::get()->getManager(SimGame::SERVER) )
      spawnImpact(&info->surfaces[0],effect,hit ? hit->getId() : 0,debris);
}

#include <simExplosion.h>
#include <simdebris.h>
#include <soundFX.h>
extern bool projectilePointVisibleToLocalView(SimManager*,const Point3F*,SimObjectId); // actual44d9ac, shared projectile member helper

//@WRITTEN 0x0048b95c ESBeam::spawnImpact
void ESBeam::spawnImpact(const CollisionSurface *surface,Int32 effect,
                                    SimObjectId ownerId,bool debris) // actual48b95c..48bb6e
{
   // a short-circuit truth value, including the
   // branch on the visibility call's result before assigning zero or one.
   const bool visible = effect <= 0 || manager == SimGame::get()->getManager(SimGame::SERVER) ||
      projectilePointVisibleToLocalView(manager,&surface->position,ownerId);
   if( effect > 0 && visible ) {
      SimExplosion *explosion = new SimExplosion(effect,-1);
      // The original body calls both setters even after a failed allocation.
      explosion->setPosition(surface->position);
      explosion->setAxis(surface->normal,false);
      SimDebrisCloud *cloud;
      if( debris ) {
         cloud = new SimDebrisCloud(
            SS_IMPACT_DEBRIS_MASS,SS_IMPACT_DEBRIS_TYPEMASK,surface->position,0.0f,Point3F(0,0,0),
            SS_IMPACT_DEBRIS_IMPULSE,surface->normal,SS_IMPACT_DEBRIS_ANGLE,Point3F(0,0,0),SS_IMPACT_DEBRIS_SPAWN_TO); // original48ba35 immediate3f860a92
      }
      manager->addObject(explosion);
      if( debris ) manager->addObject(cloud);
   } else if( manager != SimGame::get()->getManager(SimGame::SERVER) && effect > 0 ) {
      Int32 *sound = 0;
      if( effect == definition->impactEffect ) sound = &definition->impactSoundId;
      else if( effect == definition->terrainImpactEffect ) sound = &definition->terrainImpactSoundId;
      else if( effect == definition->shieldImpactEffect ) sound = &definition->shieldImpactSoundId;
      if( sound ) {
         if( *sound <= 0 ) *sound = SimExplosionTable::lookup(effect,manager)->soundID;
         if( *sound > 0 )
            Sfx::Manager::PlayAt(manager,*sound,TMat3F(EulerF(0,0,0),surface->position),Vector3F(0,0,0));
      }
   }
}


//@WRITTEN 0x0048bb74 ESBeam::processEvent
bool ESBeam::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimTimerEventType:
         return advanceTransform();
      case SimMessageEventType:
         return handleMessage( (const SimMessageEvent *)event );
   }
   return SimObject::processEvent( event );
}

//@WRITTEN 0x0048bb98 ESBeam::onAdd
bool ESBeam::onAdd()
{
   if( !SimNetObject::onAdd() )
      return false;
   if( getId() == 0 )
      manager->assignId( this, 0 );
   if( pendingAdd )
      initializeOnAdd();
   return true;
}

//@WRITTEN 0x0048bbd4 ESBeam::onRemove
void ESBeam::onRemove()
{
   if( shooter )
      clearNotify( shooter );
   if( getContainer() )
      getContainer()->removeObject( this );
   SimContainer::onRemove();
}

//@WRITTEN 0x0048bc04 ESBeam::onDeleteNotify
void ESBeam::onDeleteNotify( SimObject *object )
{
   if( object == shooter )
   {
      // The actual 0xc8-byte renderer and its +54 field are compiled/asserted in src/.
      mountPoint = segments[0].tailPoint;
      shooter = 0;
   }
   if( object == target )
      target = 0;
   SimContainer::onDeleteNotify( object );
}

//@WRITTEN 0x0048bc50 ESBeam::initializeOnAdd
void ESBeam::initializeOnAdd()
{
   addToSet( SimTimerSetId ); // original shared set id 12
   resolveDefinition();
   allocateSegments();
   lastUpdateTime = manager->getCurrentTime();
   transform( 0.0f );
   imagesBuilt = 0;
}

//@WRITTEN 0x0048bc90 ESBeam::handleMessage
bool ESBeam::handleMessage( const SimMessageEvent *event )
{
   switch( event->message )
   {
      case MessageExpire:
         if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
         {
            SimMessageEvent::post( this, manager->getCurrentTime() + 1.0f, MessageDelete );
            endMessagePosted = 1;
         }
         else
            expired = 1;
         break;
      case MessageDelete:
         deleteObject();
         break;
      default:
         break;
   }
   return true;
}

//@WRITTEN 0x0048bd64 ESBeam::advanceTransform
bool ESBeam::advanceTransform()
{
   const float now = manager->getCurrentTime();
   const float elapsed = now - lastUpdateTime;
   if( elapsed > 0.0001 ) // original double bytes 2d431cebe2361a3f
   {
      lastUpdateTime = now;
      transform( elapsed );
   }
   return true;
}

//@WRITTEN 0x0048bdb4 ESBeam::processQuery
bool ESBeam::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType: // original shared query 0x402
         return buildLitRenderImage( static_cast<SimRenderQueryImage *>( query ) );
   }
   return SimObject::processQuery( query );
}

//@WRITTEN 0x0048bdcc ESBeam::buildLitRenderImage
bool ESBeam::buildLitRenderImage(SimRenderQueryImage *query)
{
   if( expired ) return false;
   if( !(tailLength >= 0.0f) ) updateAttachedImage(); // original JB includes unordered
   TS::RenderContext *context = query->renderContext;
   GFXSurface *surface = context->getSurface();
   translucentSurface = (surface->getCaps() & 1) != 0;
   if( !imagesBuilt || segments[headIndex].translucent != segments[headIndex].drawnTranslucent ) {
      if( translucentSurface )
         imageType = 1;
      else
         imageType = 0;
      if( !textured ) {
         GFXPalette *palette = surface->getPalette();
         fillColor = palette->GetNearestColor((int)definition->beamColour[0],
                    (int)definition->beamColour[1],(int)definition->beamColour[2]);
      }
      for( Int32 index=0; index<segmentCount; ++index ) {
         if( textured ) {
            if( translucentSurface ) {
               segments[index].material.fParams.fFlags = materialFlags | 0x2000;
               strcpy(segments[index].material.fParams.fMapFile,definition->translucentTexture);
            } else {
               segments[index].material.fParams.fFlags = materialFlags | 0x1000;
               strcpy(segments[index].material.fParams.fMapFile,definition->opaqueTexture);
            }
            segments[index].material.load(*SimResource::get(manager),true);
         }
         segments[index].translucent = translucentSurface;
         segments[index].itype = (SimRenderImage::ImageType)imageType;
         segments[index].fillColor = fillColor;
      }
   }
   Int32 previous = -1;
   query->count = (headIndex + segmentCount - tailIndex) % segmentCount + 1;
   for( Int32 at = 0; at < query->count; ++at ) {
      Int32 index = (tailIndex + at) % segmentCount;
      segments[index].setSortValue(context->getCamera());
      if( !segments[index].farEdgeBuilt || SimGame::isPlayback ) {
         segments[index].farEdgeBuilt = 1;
         if( definition->facesCamera ) {
            Point3F view = context->getCamera()->getTCW().p;
            view -= segments[index].tailPoint;
            m_cross(view,segments[index].segmentDirection,&segments[index].farEdge);
         } else m_cross(ribbonAxis,segments[index].segmentDirection,&segments[index].farEdge);
         segments[index].farEdge.normalizef(); // native65ec77, not older engine normalize()/len()
         const float width = (segments[index].startDistance + definition->segmentFc) * widthSlope + baseWidth;
         segments[index].farEdge *= width;
      }
      if( !segments[index].nearEdgeBuilt || SimGame::isPlayback ) {
         segments[index].nearEdgeBuilt = 1;
         if( previous != -1 && segments[previous].farEdgeBuilt ) segments[index].nearEdge = segments[previous].farEdge;
         else {
            if( definition->facesCamera ) {
               Point3F view = context->getCamera()->getTCW().p;
               view -= segments[index].tailPoint;
               m_cross(view,segments[index].segmentDirection,&segments[index].nearEdge);
            } else m_cross(ribbonAxis,segments[index].segmentDirection,&segments[index].nearEdge);
            segments[index].nearEdge.normalizef();
            const float width = segments[index].startDistance * widthSlope + baseWidth;
            segments[index].nearEdge *= width;
         }
      }
      query->image[at] = &segments[index];
      previous = index;
   }
   imagesBuilt = 1;
   return true;
}

#include <netGhostManager.h>

IMPLEMENT_PERSISTENT_TAG( ESBeam, ESBeamPersTag );

//@WRITTEN 0x0048c4a4 ESBeam::packUpdate
DWORD ESBeam::packUpdate(Net::GhostManager *gm,DWORD mask,BitStream *stream) // actual48c4a4
{
   SSPositionRecord record;
   record.setTerrain( static_cast<SimTerrain *>( manager->findObject( SimTerrainId ) ) ); // Original performs this lookup even when mask bit0 is clear.
   if( mask & 1 ) {
      stream->writeInt(definitionId,6);
      Int32 index = -1;
      if( shooter ) index = gm->getGhostIndex(static_cast<SimNetObject*>(shooter));
      if( stream->writeFlag(index > 0) ) { // Strict >0 for attachment, unlike owner >=0 below.
         stream->writeInt(index,10);
         stream->writeInt((Int32)(((long double)mountPoint.x+32.0f)*32.0f),11);
         stream->writeInt((Int32)(((long double)mountPoint.y+32.0f)*32.0f),11);
         stream->writeInt((Int32)(((long double)mountPoint.z+32.0f)*32.0f),11);
      } else {
         Point3F position;
         if( shooter ) {
            SimObjectTransformQuery query;
            if( shooter->processQuery(&query) ) m_mul(mountPoint,query.tmat,&position);
            else position = mountPoint;
         } else position = mountPoint;
         bool changed,full;
         record.detectChange( position,&changed,&full);
         record.packPosition( stream,true );
      }
      if( definition->isGuided ) {
         if( target ) index = gm->getGhostIndex(static_cast<SimNetObject*>(target));
         if( stream->writeFlag(target && index >= 0) ) stream->writeInt(index,10);
      }
      bool changed,full;
      record.detectChange( firstSegmentEnd,&changed,&full);
      record.packPosition( stream,true );
      if( !(definition->segmentFc >= definition->range) ) stream->writeNormalVector(&aimDirection,15);
      if( !definition->facesCamera ) stream->writeNormalVector(&ribbonAxis,5);
      if( definition->turnJitter > 0.0f ) {
         Int32 value = jitterSeed;
         stream->write(4,&value);
      }
   }
   return 0;
}

//@WRITTEN 0x0048c72c ESBeam::unpackUpdate
void ESBeam::unpackUpdate(Net::GhostManager *gm,BitStream *stream) // actual48c72c
{
   SSPositionRecord record;
   Int32 index;
   record.setTerrain( static_cast<SimTerrain *>( gm->getManager()->findObject( SimTerrainId ) ) ); // Original reads gm+44, no owner traversal.
   if( manager ) return;
   definitionId = stream->readInt(6);
   definition = findProjectileDefinitionRecord(definitionId);
   // stable build: the reader and onAdd use the definition without a test; an id this client's data
   // does not define is an invalid packet (the ghost manager then deletes the beam), read no further.
   if( !definition ) {
      Net::setLastError( "Invalid packet." );
      return;
   }
#line 745
   if( stream->readFlag() ) {
      index = stream->readInt(10);
      mountPoint.x = (float)stream->readInt(11) * 0.03125f - 32.0f;
      mountPoint.y = (float)stream->readInt(11) * 0.03125f - 32.0f;
      mountPoint.z = (float)stream->readInt(11) * 0.03125f - 32.0f;
      shooter = gm->resolveGhost(index);
      if( shooter ) {
         deleteNotify(shooter);
         shooterId = shooter->getId();
      } else {
         expired = 1;
         shooterId = -1;
      }
   } else {
      record.unpack( stream );
      mountPoint = record.position;
      shooter = 0;
   }
   if( definition->isGuided && stream->readFlag() ) {
      index = stream->readInt(10);
      target = gm->resolveGhost(index);
      if( target ) deleteNotify(target);
   }
   record.unpack( stream );
   firstSegmentEnd = record.position;
   if( !(definition->segmentFc >= definition->range) ) stream->readNormalVector(&aimDirection,15);
   if( !definition->facesCamera ) stream->readNormalVector(&ribbonAxis,5);
   if( definition->turnJitter > 0.0f ) stream->read( &jitterSeed );
   pendingAdd = 1;
}

//@WRITTEN 0x0048c9ec ESBeam::getUpdatePriority
float ESBeam::getUpdatePriority( SimNetObject::CameraInfo *camera,
                                            DWORD mask, int skips )
{
   if( !( camera->camera->getType().mask() & SimVehicleObjectType ) )
      return 0.5f;
   SimObject *viewer = camera->camera;
   bool shooterViewing = viewer->getId() == shooterId;
   if( shooterViewing )
      return 1.0f;
   return 0.5f;
}

