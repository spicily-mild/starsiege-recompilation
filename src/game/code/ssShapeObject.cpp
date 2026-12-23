#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them
                                     // changed-header overlay is seen (build_tu -I order)
#include <netGhostManager.h>
#include <ssExplode.h>
#include <ssTeamRelation.h>
#include <simPlanet.h>
#include <g_surfac.h>
#include <simFire.h>
#include <simGame.h>
#include <simExplosion.h>
#include <FearPlayerPSC.h>
#include <ssAreaDamage.h>
#include <ssDamageMaterials.h>
#include <ssMissionStatistics.h>
#include <ssCampaignSquadState.h>
#include <shapeGroupRep.h>
#include <ssShapeNodes.h>
#include <ssHercQuery.h>
#include <staticBase.h>
#include <triggerCommand.h>
#include <simTerrain.h>
#include <staticInterior.h>

// The palette index the collision bounds box is drawn in.
enum { CollisionBoundsColor = 0xf4 };


extern bool  gSSCollisionDetail;
//@WRITTEN 0x00451200 StaticShape::getClass
IMPLEMENT_PERSISTENT_TAG( StaticShape, 0x00000100 );

// The debris draw has its own random stream, default-seeded.
static Random s_debrisRandom;
// The module's initialised statics, in the image's order: the persistence tag above, the
// version, three scenery shadow preferences (the preference table in ssInterp.cpp points at them), and the
// chooser rows the debris cloud draws from, retained by SimPartDebris objects; the rows are 24 bytes:
// {tag, mass, radius, probability, detailMin, detailScalePtr}.
static Int32 sg_ssShapeObjectVersion = 7;
float ssSceneryShadowSize = 0.0f;
float ssSceneryShadowShapeDetailScale = 0.5f;
float ssSceneryShadowPerspectiveScale = 1.0f;
static const Int32 s_buildingSmallDebrisTag = IDDEF_BUILDING_S_DEBRIS;       // IDDEF_BUILDING_S_DEBRIS, scripts.vol
static const Int32 s_buildingMediumDebrisTag = IDDEF_BUILDING_M_DEBRIS;      // IDDEF_BUILDING_M_DEBRIS, scripts.vol
static SimDebrisPartInfo s_shapeDebrisParts[ 4 ] = {
   { s_buildingSmallDebrisTag,  150.0f,  5.0f, 1.0f, 0.25f, &ssSceneryShadowShapeDetailScale },
   { s_buildingMediumDebrisTag, 300.0f, 20.0f, 1.0f, 0.25f, &ssSceneryShadowShapeDetailScale },
   { IDDEF_BUILDING_L_DEBRIS,   600.0f, 50.0f, 1.0f, 1.0f,  &ssSceneryShadowShapeDetailScale },
   { IDDEF_BUILDING_XL_DEBRIS, 1200.0f, 1.0e10f, 1.0f, 1.0f, &ssSceneryShadowShapeDetailScale }
};



#define SS_SHAPE_PRIORITY_MAX      15                           // the editor's priority range is 0..15 (IDITG_TARGETPRIORITY)
#define SS_SHAPE_MIN( a, b )       ( ( (a) > (b) ) ? (b) : (a) )
#define SS_SHAPE_MAX( a, b )       ( ( (a) < (b) ) ? (b) : (a) )


static inline char *shapeStrNew( const char *s )
{
   return !s ? 0 : strcpy( new char[ strlen( s ) + 1 ], s );
}


static inline float damageFromNetByte( Int32 level )
{
   return level * SS_DAMAGE_UNPACK_SCALE;
}

// The friendly half of the original inline team test: a zero mask on either side is not friendly.
static inline bool maskTeamsFriendly( UInt8 mine, UInt8 theirs )
{
   if( mine == 0 || theirs == 0 )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( mine ) ] & theirs ) == 0;
}

//@WRITTEN 0x00451208 StaticShape::StaticShape
StaticShape::StaticShape()
   : shapeInstance( 0 ), generatedPartInstance( 0 ),
     m_shapeCollFaces( false ), m_hulkCollFaces( false ), m_isShapeTransparent( false ), m_disableCollision( false )
{
   type.clear( 0x4 );
   type.set( 0x1000 );
   acknowledgeAllAnimationSequences = true;
   m_shapeCollFaces = true;
   m_hulkCollFaces = true;
   clearShapeFlag( SFIndestructible );
   m_replicatedValue = 0;
   m_burning = false;
   m_explosionSpawned = false;
   m_v5FlagB = true;
   m_v5FlagA = true;
   m_forcePreferredDisplayName = false;
   m_stateByte608 = 0;
   m_sustainableDamage = 4000.0f;
   m_currentDamage = 0.0f;
   m_damageThreshold = 1000.0f;
   m_burnDamage = 100.0f;
   m_fireNoAnim = true;
   m_hulkFrom = true;
   m_shadowMinUpdateInterval = 1000.0f;
   m_drawShadow = true;
   m_debrisEnabled = true;
   m_explosionEffectTags[ 0 ] = SS_EXPLODE_EXPLOSION_PRIMARY;
   m_explosionEffectTags[ 1 ] = m_explosionEffectTags[ 2 ] =
      m_fireEffectTags[ 0 ] = m_fireEffectTags[ 1 ] = m_fireEffectTags[ 2 ] = 0;
   m_blastDamage = 0.0f;

   m_pointA0.set( 0.0f, 0.0f, 0.0f );
   m_pointA1.set( 0.0f, 0.0f, 0.0f );
   m_pointA2.set( 0.0f, 0.0f, 0.0f );
   m_fireOffset0.set( 0.0f, 0.0f, 0.0f );
   m_fireOffset1.set( 0.0f, 0.0f, 0.0f );
   m_fireOffset2.set( 0.0f, 0.0f, 0.0f );
   m_fireEffects[ 0 ] = m_fireEffects[ 1 ] = m_fireEffects[ 2 ] = 0;
   m_floatsA[ 0 ] = m_floatsA[ 1 ] = m_floatsA[ 2 ] = 0.0f;
   m_fireDurations[ 0 ] = m_fireDurations[ 1 ] = m_fireDurations[ 2 ] = 60;
   m_fireMessageDelays[ 0 ] = m_fireMessageDelays[ 1 ] = 0;
   m_debrisOutwardImpulse = 500.0f;
   m_debrisSpawnOffset.set( 0.0f, 0.0f, 0.0f );
   m_debrisDuration = 60.0f;
   m_debrisSettingsThreshold = 0.25f;
   m_debrisExplodeProbability = 0.0f;
   m_debrisElasticity = 0.3f;
   m_debrisSinkDepth = 0.0f;

   // The first shape constructed seeds the shared utility-detail prefixes:
   // detail levels named "hulk*" and "debris*" are the non-rendering ones TS::Shape::markUtilityDetails
   // sorts to the end.  Each name is interned (case-insensitive) through the global string table.
   if( TS::Shape::fUtilityDetails.empty() )
   {
      TS::Shape::fUtilityDetails.push_back( stringTable.insert( "hulk", false ) );
      TS::Shape::fUtilityDetails.push_back( stringTable.insert( "debris", false ) );
   }

   displayNameText = NULL;
   displayNameTag = 0;
   preferredDisplayNameText = NULL;
   preferredDisplayNameTag = 0;
   m_shapeCenter.set( 0.0f, 0.0f, 0.0f );

   // The structure-script block, written inline at the end of the constructor.
   teamMask = 0;
   m_structureScripts.refreshPending = true;
   m_structureScripts.className = 0;
   m_structureScripts.hookFunctions[ SSStructureOnAdd ] = 0;
   m_structureScripts.hookFunctions[ SSStructureOnAttacked ] = 0;
   m_structureScripts.hookFunctions[ SSStructureOnEnabled ] = 0;
   m_structureScripts.hookFunctions[ SSStructureOnDisabled ] = 0;
   m_structureScripts.hookFunctions[ SSStructureOnDestroyed ] = 0;
   m_structureScripts.hookFunctions[ SSStructureOnScan ] = 0;
   m_structureScripts.lastAttackerId = 0;
}

//---------------------------------------------------------------------------------------------
StaticShape::~StaticShape()
{
   delete [] displayNameText;
   delete [] preferredDisplayNameText;
   // six operator delete[], no null test, then the members are destroyed.
   delete [] m_structureScripts.hookFunctions[ SSStructureOnAdd ];
   delete [] m_structureScripts.hookFunctions[ SSStructureOnAttacked ];
   delete [] m_structureScripts.hookFunctions[ SSStructureOnEnabled ];
   delete [] m_structureScripts.hookFunctions[ SSStructureOnDisabled ];
   delete [] m_structureScripts.hookFunctions[ SSStructureOnDestroyed ];
   delete [] m_structureScripts.hookFunctions[ SSStructureOnScan ];
}

// A deleted SimFire drops out of its slot (the first slot that holds it), then the base's
// bookkeeping.
//@WRITTEN 0x00451694 StaticShape::onDeleteNotify
void StaticShape::onDeleteNotify( SimObject *object )
{
   if( object == m_fireEffects[ 0 ] )
      m_fireEffects[ 0 ] = 0;
   else if( object == m_fireEffects[ 1 ] )
      m_fireEffects[ 1 ] = 0;
   else if( object == m_fireEffects[ 2 ] )
      m_fireEffects[ 2 ] = 0;
   Parent::onDeleteNotify( object );
}


// the shadow image renders the live shape, or the generated hulk once destroyed; a
// transparent shape (m_isShapeTransparent == true) draws translucent.  The hulk path leaves itype alone.
//@ 0x004516d4
void StaticShape::selectShadowImageShape()
{
   shadowRenderImage.owner = this;

   const bool destroyed = getIsDestroyed();
   if( !destroyed )
   {
      shadowRenderImage.shape = shapeInstance;
      if( m_isShapeTransparent == true )
         shadowRenderImage.itype = SimRenderImage::Translucent;
      else
         shadowRenderImage.itype = SimRenderImage::Normal;
   }
   else
      shadowRenderImage.shape = generatedPartInstance;

   if( shadowRenderImage.shape != 0 )
      shadowRenderImage.transform = getTransform();

   shadowRenderImage.restartShadowUpdates();
}

enum
{
   SSStructureScriptFunctionNameCapacity = 256,
   SSStructureScriptArgumentCapacity = 16
};


// Looks a structure script function up by name (fnLookup).  *result is set to NULL first; then
// Console->isFunction and strnew.  The function buffer is 256 bytes, as in the engine's
// SimTrigger::fnLookup.  There is no bounds check: a name plus class name plus
// "structure::onDestroyed" over 255 characters smashes the frame.
//@WRITTEN 0x00451758 StaticShape::lookupScriptFunction
void StaticShape::lookupScriptFunction( const char *fn, const char *name, char **result )
{
   *result = NULL;

   char function[ SSStructureScriptFunctionNameCapacity ];

   if( name )
   {
      strcpy( function, name );
      strcat( function, "::" );
      strcat( function, fn );
      if( Console->isFunction( function ) )
         *result = strnew( function );
   }

   if( !*result && m_structureScripts.className )
   {
      strcpy( function, m_structureScripts.className );
      strcat( function, "::" );
      strcat( function, fn );
      if( Console->isFunction( function ) )
         *result = strnew( function );
   }

   if( !*result )
   {
      if( Console->isFunction( fn ) )
         *result = strnew( fn );
   }
}


// Gated on the pending flag.  The six hook slots are freed and then refilled in the same order,
// with the object name read once.  operator delete[] on a null is a no-op, so the slots are freed
// without a test; fnLookup's opening `*result = NULL` is what makes the dangling slots safe.
//@WRITTEN 0x0045195c StaticShape::refreshStructureScriptHooks
void StaticShape::refreshStructureScriptHooks()
{
   if( m_structureScripts.refreshPending )
   {
      delete [] m_structureScripts.hookFunctions[ SSStructureOnAdd ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnAttacked ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnEnabled ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnDisabled ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnDestroyed ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnScan ];

      const char *name = getName();
      lookupScriptFunction( "structure::onAdd", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnAdd ] );
      lookupScriptFunction( "structure::onAttacked", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnAttacked ] );
      lookupScriptFunction( "structure::onEnabled", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnEnabled ] );
      lookupScriptFunction( "structure::onDisabled", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnDisabled ] );
      lookupScriptFunction( "structure::onDestroyed", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnDestroyed ] );
      lookupScriptFunction( "structure::onScan", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnScan ] );

      m_structureScripts.refreshPending = false;
   }
}


// cdecl varargs.  A client runs nothing.  The refresh runs before
// *fn is read; then argv[0] = *fn and the remaining arguments are copied from the caller's vararg
// vector into one sixteen-slot array, which is passed to Console->execute with a trailing zero
// (its privilegeLevel parameter, console.h:117).  Same routine as callVehicleScript.
// The original loop has no argc clamp; values above sixteen overrun the local argv array.
// Its six callers use counts 2, 2, 2, 3, 3 and 4.
const char *StaticShape::runStructureScript( Int32 argc, char **fn, ... )
{
   if( !manager->isServer() )
      return 0;

   va_list args;
   va_start( args, fn );

   refreshStructureScriptHooks();

   if( !*fn )
      return 0;

   const char *argv[ SSStructureScriptArgumentCapacity ];
   argv[ 0 ] = *fn;

   for( int i = 1; i < argc; i++ )
      argv[ i ] = va_arg( args, const char * );
   va_end( args );

   return Console->execute( argc, argv, 0 );
}

// Replace this shape's part material (m_damagePartIndex) with damage-state material `material`.
// Original order: no shape instance or a negative part index bails; the table initializes lazily.
//@WRITTEN 0x00451ab8 StaticShape::applyDamageMaterialOverride
void StaticShape::applyDamageMaterialOverride( Int32 material )
{
   if( shapeInstance && m_damagePartIndex >= 0 )
      shapeInstance->setDamageMaterial( m_damagePartIndex, getDamageMaterials()[ material ] );
}

//@WRITTEN 0x00451b30 StaticShape::playAnimSequence
void StaticShape::playAnimSequence( Int32 sequence, bool forward )
{
   if( sequence < 0 || sequence > NumParts - 1 || !m_parts[ sequence ].m_thread )
   {
      Console->printf( "StaticShape::playAnimSequence:  sequence %i not in range", sequence );
      return;
   }
   setAnimation( sequence, true );
   if( m_parts[ sequence ].m_flag != forward )
   {
      m_parts[ sequence ].m_flag = forward;
      setMaskBits( NetMaskPartFlags );
   }
}

//@WRITTEN 0x00451ba0 StaticShape::stopAnimSequence
void StaticShape::stopAnimSequence( Int32 sequence )
{
   if( sequence < 0 || sequence > NumParts - 1 || !m_parts[ sequence ].m_thread )
   {
      Console->printf( "StaticShape::stopAnimSequence:  sequence %i not in range", sequence );
      return;
   }
   setAnimation( sequence, false );
}

//@WRITTEN 0x00451bd4 StaticShape::setAnimSequence
void StaticShape::setAnimSequence( Int32 sequence, float position )
{
   if( sequence < 0 || sequence > NumParts - 1 || !m_parts[ sequence ].m_thread )
   {
      Console->printf( "StaticShape::setAnimSequence:  sequence %i not in range", sequence );
      return;
   }
   m_parts[ sequence ].m_thread->SetPosition( position );
   setMaskBits( NetMaskPartThread0 << sequence );
   setAnimation( sequence, false );
}

// Select the active collision instance and detail, copy the object's transform,
// update the primary shape's damage material and record the shape center/radius tuple.
void StaticShape::resolveCollisionImage()
{
   const bool destroyed = getIsDestroyed();
   if( !destroyed )
   {
      collisionImage.shapeInst = shapeInstance;
      if( bool( m_resShape ) == true )
      {
         collisionImage.collisionDetail = m_resShape->findDetail( "coll0" );
         if( collisionImage.collisionDetail == -1 )
            collisionImage.collisionDetail = 0;
      }
   }
   else
   {
      collisionImage.shapeInst = generatedPartInstance;
      if( !m_hulkFrom && bool( m_resHulk ) == true )
      {
         collisionImage.collisionDetail = m_resHulk->findDetail( "coll0" );
         if( collisionImage.collisionDetail == -1 )
            collisionImage.collisionDetail = 0;
      }
      else
         collisionImage.collisionDetail = 0;
   }

   collisionImage.transform = getTransform();
   collisionImage.transform.flags = 3;

   if( shapeInstance )
   {
      const Int32 node = shapeInstance->getShape().findNode( "coll0" );
      m_damagePartIndex = shapeNodeFirstMaterialIndex( &shapeInstance->getShape(), node );
      applyDamageMaterialOverride( 0 );
      m_shapeCenter = shapeInstance->getShape().fCenter;
   }

   refreshCollisionLevel();
}

//@WRITTEN 0x00451d98 StaticShape::buildContainerBox
void StaticShape::buildContainerBox( const TMat3F &transform, Box3F *box )
{
   TS::ShapeInstance *shape;
   if( collisionImage.shapeInst )
      shape = collisionImage.shapeInst;
   else if( shadowRenderImage.shape )
      shape = shadowRenderImage.shape;
   else
   {
      box->fMin.set( -1.0e11f, -1.0e11f, -1.0e11f );
      box->fMax.set( -1.0e11f, -1.0e11f, -1.0e11f );
      return;
   }

   Box3F localBox;
   shape->getNode( 0 )->fObjectList[ 0 ]->getBox( shape, localBox );
   TMat3F composite;
   m_mul( shape->fRootDeltaTransform, transform, &composite );
   m_mul( localBox, composite, box );

   SimObject *terrain = manager->findObject( SimTerrainId );
   if( !terrain )
   {
      SimObject *self = this;
      const SimTime retryTime = manager->getCurrentTime() + 1.0f;
      SimMessageEvent *event = new SimMessageEvent;
      event->time = retryTime;
      event->message = 0x84;
      self->postEvent( event, false );
   }
   if( manager && SimPlanet::shadows && m_drawShadow &&
       manager != SimGame::get()->getManager( SimGame::SERVER ) && terrain )
   {
      shadowRenderImage.castShadow = true;
      shadowRenderImage.lightDirection = SimPlanet::shadowDirection;
      if( !shadowRenderImage.root )
         shadowRenderImage.root = findObject( manager, SimRootContainerId, shadowRenderImage.root );
      shadowRenderImage.transform = transform;
      shadowRenderImage.shape = shape;
      Box3F shadowBox;
      if( shadowRenderImage.getShadowBox( shadowBox ) )
      {
         box->fMin.setMin( shadowBox.fMin );
         box->fMax.setMax( shadowBox.fMax );
      }
   }
   updateShadowLighting();
}

// The damage parent as the StaticShape's ShapeGroupRep, NULL-safe.  shapeFlagsChanged tests the member, then calls this: the
// original tests the member's load again and reloads it for the result.
inline ShapeGroupRep *StaticShape::getDamageGroup()
{
   ShapeGroupRep *group = m_pDamageParent ? static_cast<ShapeGroupRep *>( m_pDamageParent ) : 0;
   return group;
}

//@WRITTEN 0x00452028 StaticShape::shapeFlagsChanged
void StaticShape::shapeFlagsChanged()
{
   // A recovered resource transition is required when a previously destroyed resource is restored.
   if( manager && !testShapeFlag( SFIsDestroyed ) && m_explosionSpawned )
   {
      unloadingResources();
      loadedResources();
      animationParamsChanged();
      m_explosionSpawned = false;
      if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
         clearShapeFlag( SSDamageEffectsActiveFlag );
      m_burning = false;
   }

   selectShadowImageShape();
   resolveCollisionImage();
   if( m_pDamageParent )
      getDamageGroup()->refreshBoundingBox();

   setPosition( getTransform(), true );

   Parent::shapeFlagsChanged();

   if( manager && testShapeFlag( SFIsDestroyed ) && !m_explosionSpawned )
   {
      type.clear( 0x30000 );
      char attackerId[ 8 ];
      itoa( (int) m_structureScripts.lastAttackerId, attackerId, 10 );
      runStructureScript( 3,
                            &m_structureScripts.hookFunctions[ SSStructureOnDestroyed ],
                            m_structureScripts.objectIdText, attackerId );
      spawnExplosion();

      if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
      {
         m_burning = false;
         clearShapeFlag( SSDamageEffectsActiveFlag );
         postBlastIfDamageThresholdMet();
         if( gCampaignRoster.saveGameLoaded )
            gMissionStatistics.recordDestroyedObject( manager,
                                                      m_structureScripts.lastAttackerId,
                                                      this );
      }
   }

   if( manager && testShapeFlag( SSDamageEffectsActiveFlag ) )
      markShapeDamagedOnce();

   if( manager && manager != SimGame::get()->getManager( SimGame::SERVER ) )
   {
      const bool destroyed = testShapeFlag( SFIsDestroyed );
      if( m_fireEffects[ 0 ] )
         m_fireEffects[ 0 ]->setLight( destroyed );
      if( m_fireEffects[ 1 ] )
         m_fireEffects[ 1 ]->setLight( destroyed );
      if( m_fireEffects[ 2 ] )
         m_fireEffects[ 2 ]->setLight( destroyed );
   }
}

// The image and collision image stop retaining their resource-backed instances before the two
// virtual deleting-destructor calls.
//@WRITTEN 0x00452248 StaticShape::unloadingResources
void StaticShape::unloadingResources()
{
   shadowRenderImage.shape = 0;
   collisionImage.shapeInst = 0;

   if( shapeInstance )
   {
      for( Int32 i = 0; i < getMaxAnimations(); ++i )
      {
         TS::ShapeInstance::Thread *thread =
            (TS::ShapeInstance::Thread *) m_parts[i].m_thread;
         if( thread )
         {
            shapeInstance->DestroyThread( thread );
            m_parts[i].m_thread = 0;
         }
         m_parts[i].m_animationTime = -1.0f;
      }
   }

   delete shapeInstance;
   delete generatedPartInstance;
   shapeInstance = 0;
   generatedPartInstance = 0;
}

// The primary instance is built only when the resource handle has a payload.  With no explicit
// hulk resource, the generated part instance is used instead.
//@WRITTEN 0x004522d8 StaticShape::loadedResources
void StaticShape::loadedResources()
{
   ResourceManager *resourceManager = SimResource::get( manager );

   if( bool( m_resShape ) == true )
      shapeInstance = new ESShapeInstance( m_resShape, *resourceManager );

   if( bool( m_resHulk ) != true && m_hulkFrom )
      buildGeneratedPartInstance( resourceManager );

   selectShadowImageShape();
   resolveCollisionImage();
}

//@WRITTEN 0x0045238c StaticShape::buildGeneratedPartInstance
void StaticShape::buildGeneratedPartInstance( ResourceManager *resourceManager )
{
   if( !shapeInstance )
      return;

   Int32 detailCount = 0;
   const Vector<TS::Shape::Detail> &details = shapeInstance->getShape().fDetails;
   while( detailCount < details.size() &&
          !IsEqual( details[ detailCount ].fSize, 0.0f ) )
      ++detailCount;

   TS::PartInstance *parts = new TS::PartInstance( shapeInstance, *resourceManager );
   TS::ShapeInstance::NodeInstance *detail = 0;
#ifdef __clang__
   static char detailName[] = "hulk*";       // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
   char *detailName = "hulk*";
#endif
#line 591
   for( Int32 i = 0; i < detailCount; ++i )
   {
      detailName[4] = (char) ( '0' + i );
      const Int32 detailIndex = shapeInstance->getShape().findDetail( detailName );
      if( detailIndex < 0 && i == 0 )
      {
         delete parts;
         return;
      }
      if( detailIndex >= 0 )
      {
         detail = shapeInstance->getDetail( detailIndex );
         shapeInstance->animateDetail( detailIndex );
      }
      parts->addDetail( shapeInstance, detail, *resourceManager );
   }
   parts->setBox();
   generatedPartInstance = parts;
}

//@WRITTEN 0x004524d0 StaticShape::animationParamsChanged
void StaticShape::animationParamsChanged()
{
   for( Int32 i = 0; i < getMaxAnimations(); ++i )
   {
      TS::ShapeInstance::Thread *thread = m_parts[ i ].m_thread;
      if( thread )
      {
         shapeInstance->DestroyThread( thread );
         m_parts[ i ].m_thread = 0;
      }
      m_parts[ i ].m_animationTime = -1.0f;
   }

   if( shapeInstance )
   {
      for( Int32 i = 0; i < getCurrNumAnimations(); ++i )
      {
         const SimTSShape::AnimationParams &params = m_animParams[ i ];
         Part &part = m_parts[ i ];
         part.m_thread = shapeInstance->CreateThread();
         part.m_animationTime = manager->getCurrentTime();
         part.m_thread->SetSequence( params.seqIndex, 0.0f, true );
         // A slot whose duration is 0.0 (community maps) plays the sequence at its own length; the
         // division by zero ended the server while the .mis loaded.
         float timeScale = 1.0f;
         if( params.animDuration != 0.0f )
            timeScale = shapeInstance->getShape().getSequence( params.seqIndex ).fDuration /
                        params.animDuration;
#line 636
         part.m_thread->setTimeScale( timeScale );
         part.m_thread->SetTime( 0.0f );
      }
   }
}

// The animations whose playing bit just turned on restart their clock at the manager's current
// time; any change marks the animation mask.  SimTSShape declares this slot pure.
//@WRITTEN 0x004525b0 StaticShape::playingAnimationsChanged
void StaticShape::playingAnimationsChanged( const UInt8 oldPlaying )
{
   UInt8 changed = getPlayingAnimations() ^ oldPlaying;
   if( !changed )
      return;

   UInt8 playing = false;
   for( Int32 i = 0; i < getCurrNumAnimations(); ++i )
   {
      const UInt8 wasChanged = ( ( 1 << i ) & changed ) != 0;
      if( wasChanged != true )
         continue;
      else
      {
         playing = ( ( 1 << i ) & getPlayingAnimations() ) != 0;
         if( playing == true )
         {
            Part &part = m_parts[ i ];
            part.m_animationTime = manager->getCurrentTime();
         }
      }
   }
   setMaskBits( NetMaskPartFlags );
}


// StaticShape::runStructureScript is the one caller for onAdd, onEnabled, onDisabled, onDestroyed,
// onAttacked and onScan.

//@ 0x00452634
void StaticShape::refreshCollisionLevel()
{
   // The state byte is compared with true, so any other value is BBox.  A destroyed shape
   // collides by its hulk's setting.
   const bool destroyed = getIsDestroyed();
   if( !destroyed )
      collisionImage.collisionLevel = m_shapeCollFaces == true ? SimCollisionTS3Image::CollideFaces
                                                         : SimCollisionTS3Image::CollideBBox;
   else
      collisionImage.collisionLevel = m_hulkCollFaces == true ? SimCollisionTS3Image::CollideFaces
                                                         : SimCollisionTS3Image::CollideBBox;
}

//@WRITTEN 0x00452678 StaticShape::processEvent
bool StaticShape::processEvent( const SimEvent *ev )
{
   switch( ev->type )
   {
      case SimEditEventType:
         return onSimEditEvent( static_cast<const SimEditEvent *>( ev ) );

      case SimDamageEventType:
         return handleDamageEvent( const_cast<SimDamageEvent *>(
                                      static_cast<const SimDamageEvent *>( ev ) ) );

      case SS_EV_TRIGGER_VOLUME:
         return updateTrackedObjects( static_cast<const TargeteurChangedEvent *>( ev ) );

      case SimTriggerEventType:
         return onSimTriggerEvent( static_cast<const SimTriggerEvent *>( ev ) );

      case SimMessageEventType:
         return onSimMessageEvent( static_cast<const SimMessageEvent *>( ev ) );

      case SS_EV_RUN_TRIGGER:
         return runScanScript( static_cast<const ScanEvent *>( ev ) );

      default:
         return Parent::processEvent( ev );
   }
}

// The StaticShape event members for the target-list (0x452) and scan (0x469) events; their data
// layouts are in ssTriggerCommand.h. The touch-list leave path sets no dirty bit where the
// append path sets 0x80.

// The bit handleDamageEvent sets when the damage moves. The Vehicle twin of this arm uses 8.
#define SS_SHAPE_MASK_TOUCH_LIST   NetMaskVisibility


// StaticShape's TargeteurChangedEvent arm.
//@WRITTEN 0x004526d4 StaticShape::updateTrackedObjects
bool StaticShape::updateTrackedObjects( const TargeteurChangedEvent *event )
{
   if( event->entering != 0 )
   {
      Vector<Targeteur> &touch = m_trackedObjects;
      Targeteur entry( event->vehicle->getId(), event->vehicle->ownerClientId );
      touch.push_back( entry );
      setMaskBits( SS_SHAPE_MASK_TOUCH_LIST );
   }
   else
   {
      const SimObjectId leavingId = event->vehicle->getId();
      Targeteur *entry = m_trackedObjects.begin();
      while( entry != m_trackedObjects.end() )
         if( entry->id == leavingId )
            m_trackedObjects.erase( entry );                  // pointer difference, rescan compacted slot
         else
            ++entry;
   }
   return true;
}

// The server side of StaticShape's damage handling: handleDamageEvent decides whether
// a Fire event should produce another one, and postShapeDamageEvent produces it.

// The event pointer is dereferenced at once, with no null check, as in the original.
//@WRITTEN 0x004527b8 StaticShape::onSimMessageEvent
bool StaticShape::onSimMessageEvent( const SimMessageEvent *event )
{
   switch( event->message )
   {
      case SS_SHAPEMSG_SET_DESTROYED:
         setShapeFlag( SFIsDestroyed );
         break;

      case SS_SHAPEMSG_SPAWN_SLOT_2:
         lookupFireEffect( 2 );
         break;

      case SS_SHAPEMSG_SPAWN_SLOT_3:
         lookupFireEffect( 3 );
         break;

      case SS_SHAPEMSG_REAPPLY_XFORM:
         setPosition( getTransform(), true );
         break;

      default:
         return Parent::onSimMessageEvent( event );
   }
   return true;
}

// StaticShape's ScanEvent arm.
//@WRITTEN 0x00452844 StaticShape::runScanScript
bool StaticShape::runScanScript( const ScanEvent *event )
{
   char idText[ 8 ];                                          // original frame reserves 8 bytes
   itoa( event->source->getId(), idText, 10 );

   const char *stateTag = getDisplayName( -1 );
   runStructureScript( 4,
                         &m_structureScripts.hookFunctions[ SSStructureOnScan ],
                         m_structureScripts.objectIdText, idText, stateTag );
   return true;
}


// Damage from something not hostile is scaled to one percent, unless the server has
// $server::TeamDamage set or this is a saved (single-player) game. applyAreaDamageAndImpulse
// has the same rule but picks 0.1 or 0.01 by gSaveGameLoaded; here a saved game
// suppresses the scaling altogether.
bool StaticShape::handleDamageEvent( SimDamageEvent *ev )
{
   // Self-inflicted damage is never scaled.
   if( ev->origin != id )
   {
      if( !teamsHostile( teamMask, (UInt8) ev->team )
          && !gCampaignRoster.saveGameLoaded
#if STARSIEGE_VERSION >= 1004
          && !Console->getBoolVariable( "$server::TeamDamage", false ) )   // 1.004: off when unset
#else
          && !Console->getBoolVariable( "$server::TeamDamage", true ) )
#endif
      {
         ev->damageValue *= 0.01f;
      }
   }

   // Saved before the engine handler runs and compared after it: the dirty bit below is about
   // whether the handler moved the damage, not about this event's magnitude.
   const float before = m_currentDamage;

   // Only General (0) and Collision (1) record an attacker; Fire and the rest leave the previous one.
   if( ev->origin != 0 && ( ev->damageType == SimDamageEvent::General
                         || ev->damageType == SimDamageEvent::Collision ) )
   {
      m_structureScripts.lastAttackerId = ev->origin;
   }

   // The engine's own handler, inherited from SimShape.
   onSimDamageEvent( ev );

   // A clamp to the sustainable damage.
   m_currentDamage = ( m_currentDamage < m_sustainableDamage ) ? m_currentDamage : m_sustainableDamage;

   // Borland lowers float `==` to a ZF test that is true when unordered, so a NaN on either side
   // takes the "unchanged" branch and the dirty bit is not set. Keep the comparison unordered.
   if( !( before == m_currentDamage ) )
      setMaskBits( NetMaskVisibility );

   // runStructureScript refreshes the six hook names before it reads the slot. argv is (fn, myId,
   // attackerId): objectIdText is this object's own id, rendered by onAdd; buf is the attacker's.
   if( m_structureScripts.lastAttackerId != 0 )
   {
      char buf[ 8 ];
      itoa( (int) m_structureScripts.lastAttackerId, buf, 10 );
      runStructureScript( 3,
                            &m_structureScripts.hookFunctions[ SSStructureOnAttacked ],
                            m_structureScripts.objectIdText, buf );
   }

   // A burning object that is still below its maximum reschedules itself. damageType 2 is Fire.
   if( ev->damageType == SimDamageEvent::Fire
       && m_burning
       && m_currentDamage < m_sustainableDamage )
   {
      postShapeDamageEvent();
   }

   return true;
}

// A NaN fails the `>= 0` test below, so the virtual damage call runs for it; only an ordered, nonnegative value skips it.
// Keep this as the source `<` predicate.
//@WRITTEN 0x004529e4 StaticShape::onSimTriggerEvent
bool StaticShape::onSimTriggerEvent( const SimTriggerEvent *event )
{
   if( event->action != SimTriggerEvent::Heal )
      return false;

   if( event->value < 0.0f )
      acceptForwardedDamage( (double) -event->value );

   return true;
}

// A compare tree over the query type; every arm is one helper call and the default is the base.
// The render image, the collision image, the two visibility replies and the transform record are
// the arms.
//@WRITTEN 0x00452a1c StaticShape::processQuery
bool StaticShape::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return buildRenderImageAndShadow( (SimRenderQueryImage *) query );
      case SimCollisionImageQueryType:
         return buildCollisionImageAndAdvanceThreads( (SimCollisionImageQuery *) query );
      case SS_QUERY_VEHICLE_STATE:
         return fillMinimalRenderQueryReplyIfVisible( (SSVehicleStateQuery *) query );
      case SS_QUERY_TARGET:
         return fillRenderQueryReplyIfVisible( (SSTargetQueryReply *) query );
      case SS_QUERY_MOUNT_NODE:
         return copyTransformAndExtraVectorToRecord( (SSMountNodeQuery *) query );
      default:
         return Parent::processQuery( query );
   }
}

//@WRITTEN 0x00452a68 StaticShape::fillMinimalRenderQueryReplyIfVisible
bool StaticShape::fillMinimalRenderQueryReplyIfVisible( SSVehicleStateQuery *reply )
{
   if( !m_v5FlagB || !m_v5FlagA )
      return false;

   reply->objectType = getType();
   reply->teamMask = teamMask;
   reply->signatureWeight = 2.0f;
   reply->flags = 0;
   return true;
}

// The fuller twin of the minimal reply above.  The shape's display-name tag and text become the
// reply's definition and display fields; the text is stored only when it is non-null.
//@WRITTEN 0x00452aa8 StaticShape::fillRenderQueryReplyIfVisible
bool StaticShape::fillRenderQueryReplyIfVisible( SSTargetQueryReply *reply )
{
   if( !m_v5FlagB || !m_v5FlagA )
      return false;

   reply->objectType = getType();
   reply->teamMask = teamMask;
   reply->definitionBase = displayNameTag;
   if( displayNameText )
      reply->displayText = displayNameText;
   reply->shapeInstance = shapeInstance;
   reply->animationThread = 0;
   return true;
}

// Copies the transform out to the record, zeroes its two point triples and copies the shape's
// extra vector in.  Always true.
//@WRITTEN 0x00452b00 StaticShape::copyTransformAndExtraVectorToRecord
bool StaticShape::copyTransformAndExtraVectorToRecord( SSMountNodeQuery *record )
{
   record->tmat = getTransform();
   Point3F *linearVelocity = (Point3F *) record->linearVelocity;
   linearVelocity->set( 0, 0, 0 );
   Point3F *zeroedTriple = (Point3F *) record->angularVelocity;
   zeroedTriple->set( 0, 0, 0 );
   record->nodePosition = m_shapeCenter;
   return true;
}


// The type word: see inc/ssShapeObject.h for 0x21060 / 0x31060. Four writers of bit 0x20000 and
// one clearer.

//@WRITTEN 0x00452b58 StaticShape::onAdd
bool StaticShape::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   // Adds the shape to the root container: SimTSShape::onAdd adds to none, and without it every
   // container query (sensor sweep, LOS, collision) misses the shape. No null test, as in the original.
   SimContainer *rootType = 0;                                   // findObject's typing argument, held in a variable
   SimContainer *root = findObject( manager, SimRootContainerId, rootType );
   root->addObject( this );

   // No damage parent: type |= 0x20000, else &= ~0x20000.
   if( m_pDamageParent != NULL )
      type.clear( SSDamageableObjectType );
   else
      type.set( SSDamageableObjectType );

   // Server only: re-arm the hook refresh, render the id, run onAdd and onEnabled.
   if( manager->isServer() )
   {
      m_structureScripts.refreshPending = true;
      itoa( getId(), m_structureScripts.objectIdText, 10 );
      runStructureScript( 2,
                            &m_structureScripts.hookFunctions[ SSStructureOnAdd ], m_structureScripts.objectIdText );
      runStructureScript( 2,
                            &m_structureScripts.hookFunctions[ SSStructureOnEnabled ], m_structureScripts.objectIdText );
   }

   // the initial burn notification uses the server's remaining-damage
   // threshold, while clients use the replicated 0x1fc damage bit.
   if( ( SimGame::get()->getManager( SimGame::SERVER ) == manager &&
         m_sustainableDamage - m_currentDamage < m_damageThreshold ) ||
       ( SimGame::get()->getManager( SimGame::SERVER ) != manager &&
         testShapeFlag( SSDamageEffectsActiveFlag ) ) )
      markShapeDamagedOnce();

   // On the server manager, the two names held as text are interned as dictionary defines
   // (SimTagDictionary::getDefine) into the tag fields and, when the dictionary knows them, the text is freed.
   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      if( displayNameText && !displayNameTag )
      {
         displayNameTag = SimTagDictionary::getDefine( manager, displayNameText );
         if( displayNameTag )
         {
            delete [] displayNameText;
            displayNameText = 0;
         }
      }
      if( preferredDisplayNameText && !preferredDisplayNameTag )
      {
         preferredDisplayNameTag = SimTagDictionary::getDefine( manager, preferredDisplayNameText );
         if( preferredDisplayNameTag )
         {
            delete [] preferredDisplayNameText;
            preferredDisplayNameText = 0;
         }
      }
   }
   return true;
}

//@WRITTEN 0x00452ce4 StaticShape::onRemove
// Notify links are removed before the inherited container removal path.
void StaticShape::onRemove()
{
   if( m_fireEffects[ 0 ] )
      clearNotify( m_fireEffects[ 0 ] );
   if( m_fireEffects[ 1 ] )
      clearNotify( m_fireEffects[ 1 ] );
   if( m_fireEffects[ 2 ] )
      clearNotify( m_fireEffects[ 2 ] );
   unloadingResources();
   Parent::onRemove();
}

// The base stores the parent, then the contact bit follows the pointer: a parented shape is not a
// contact on its own, its group is.
void StaticShape::setDamageParent( SimShapeGroupRep *io_pParent )
{
   Parent::setDamageParent( io_pParent );
   if( m_pDamageParent != NULL )
      type.clear( SSDamageableObjectType );
   else
      type.set( SSDamageableObjectType );
}

void StaticShape::clearDamageParent()
{
   Parent::clearDamageParent();
   type.set( SSDamageableObjectType );
}


void StaticShape::acceptForwardedDamage( const double amount )
{
   SimShape::acceptForwardedDamage( amount );

   if( !( m_sustainableDamage - m_currentDamage >= m_damageThreshold ) )
      markShapeDamagedOnce();
}

//@WRITTEN 0x00452da8 StaticShape::spawnExplosion
void StaticShape::spawnExplosion()
{
   const bool wasSpawned = m_explosionSpawned;
   m_explosionSpawned = true;
   if( !manager )
      return;

   if( manager == SimGame::get()->getManager( SimGame::SERVER ) || wasSpawned )
      return;

   if( m_explosionEffectTags[ 0 ] > 0 )
   {
      SimExplosion *explosion = new SimExplosion( m_explosionEffectTags[ 0 ], -1 );
      explosion->setPosition( getLinearPosition() );
      const Point3F axis( 0.0f, 0.0f, 1.0f );
      explosion->setAxis( axis, false );
      manager->addObject( explosion );
      explosion->setDetonationTime( (float) m_floatsA[ 0 ] );
   }

   if( m_explosionEffectTags[ 1 ] > 0 )
   {
      SimExplosion *explosion = new SimExplosion( m_explosionEffectTags[ 1 ], -1 );
      explosion->setPosition( getLinearPosition() );
      const Point3F axis( 0.0f, 0.0f, 1.0f );
      explosion->setAxis( axis, false );
      manager->addObject( explosion );
      explosion->setDetonationTime( (float) m_floatsA[ 1 ] );
   }

   if( m_explosionEffectTags[ 2 ] > 0 )
   {
      SimExplosion *explosion = new SimExplosion( m_explosionEffectTags[ 2 ], -1 );
      explosion->setPosition( getLinearPosition() );
      const Point3F axis( 0.0f, 0.0f, 1.0f );
      explosion->setAxis( axis, false );
      manager->addObject( explosion );
      explosion->setDetonationTime( (float) m_floatsA[ 2 ] );
   }

   if( m_fireEffectTags[ 0 ] > 0 )
      markShapeDamagedOnce();

   if( m_fireEffects[ 0 ] && m_fireDurations[ 0 ] < 0.05f )
      SimMessageEvent::post( m_fireEffects[ 0 ], manager->getCurrentTime(), -1 );
   if( m_fireEffects[ 1 ] && m_fireDurations[ 1 ] < 0.05f )
      SimMessageEvent::post( m_fireEffects[ 1 ], manager->getCurrentTime(), -1 );
   if( m_fireEffects[ 2 ] && m_fireDurations[ 2 ] < 0.05f )
      SimMessageEvent::post( m_fireEffects[ 2 ], manager->getCurrentTime(), -1 );

   if( !m_debrisEnabled || !shapeInstance )
      return;

   TS::ShapeInstance *instance = shapeInstance;

   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   Vehicle *control = psc->ssGetControlObject();
   Int32 selectedDetail;
   if( control )
   {
      Point3F distance = getTransform().p - control->getTransform().p;
      float distanceSquared = m_dot( distance, distance );
      float inverseDistance;
      if( distanceSquared < 1.0f )
         inverseDistance = 1.0f;
      else
         inverseDistance = m_invsqrtf( distanceSquared );
      float radius = instance->getShape().fRadius;
      float projectedSize = 1185.0f * radius * 0.4f * inverseDistance;
      selectedDetail = instance->getShape().selectDetail( projectedSize );
   }
   else
      selectedDetail = 0;

   if( selectedDetail < 0 )
      return;

   // The finest "debris<n>" detail at or below the selected one; the digit is written into the name.
   Int32 detailIndex = -1;
#ifdef __clang__
   static char detailName[] = "debris*";     // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
   char *detailName = "debris*";                                   // the writable literal; the digit is stored at +6
#endif
#line 1130
   while( selectedDetail >= 0 && detailIndex < 0 )
   {
      detailName[ 6 ] = (char) ( '0' + selectedDetail );
      detailIndex = instance->getShape().findDetail( detailName );
      --selectedDetail;
   }
   if( detailIndex < 0 )
      detailIndex = 0;

   instance->setDetailLevel( detailIndex );
   instance->animate();

   Point3F debrisPosition;
   m_mul( m_debrisSpawnOffset, getTransform(), &debrisPosition );
   SimPartDebrisCloud *cloud = new SimPartDebrisCloud(
      instance, getTransform(), debrisPosition, s_shapeDebrisParts,
      Point3F( 0.0f, 0.0f, 0.0f ), m_debrisOutwardImpulse, Point3F( 0.0f, 0.0f, 0.0f ), 1000.0f );
   manager->addObject( cloud );

   VectorPtr<SimDebris *> &debris = cloud->getDebrisList();
   for( Int32 i = 0; i < debris.size(); ++i )
   {
      if( s_debrisRandom.getFloat( 0.0f, 1.0f ) < m_debrisSettingsThreshold )
      {
         debris[ i ]->setCollisionMask( 0 );
         debris[ i ]->setExplosion( 0, -1.0f );
         debris[ i ]->setDuration( 10.0f );
      }
      else
      {
         debris[ i ]->setDuration( m_debrisDuration );
         debris[ i ]->setSinkDepth( m_debrisSinkDepth );
         debris[ i ]->setExplodeProbability( m_debrisExplodeProbability );
         debris[ i ]->setElasticity( m_debrisElasticity );
      }
   }
}

//@WRITTEN 0x004535a4 StaticShape::lookupFireEffect
// Takes original slots 1..3; convert only when indexing the zero-based C++ arrays.
void StaticShape::lookupFireEffect( Int32 slot )
{
   if( !manager )
      return;

   Int32 tag;
   Int32 duration;
   Point3F offset;
   switch( slot )
   {
      case 1:
         tag = m_fireEffectTags[ 0 ];
         duration = m_fireDurations[ 0 ];
         offset = m_fireOffset0;
         break;
      case 2:
         tag = m_fireEffectTags[ 1 ];
         duration = m_fireDurations[ 1 ];
         offset = m_fireOffset1;
         break;
      case 3:
         tag = m_fireEffectTags[ 2 ];
         duration = m_fireDurations[ 2 ];
         offset = m_fireOffset2;
         break;
      default:
         return;
   }

   if( duration < 0.05f )
   {
      if( m_explosionSpawned )
         return;
      duration = 36000;
   }

   const SimFireRecord *record = SimFireTable::lookup( tag, manager );
   if( !record )
      return;

   SimFire *fire = new SimFire( record, (float) duration );
   fire->setObject( this, offset );
   const Point3F smokeVelocity( 0.0f, 0.0f, 15.0f );
   fire->setSmokeVel( smokeVelocity );
   manager->addObject( fire );
   deleteNotify( fire );
   switch( slot )
   {
      case 1: m_fireEffects[ 0 ] = fire; break;
      case 2: m_fireEffects[ 1 ] = fire; break;
      case 3: m_fireEffects[ 2 ] = fire; break;
   }
}

//@WRITTEN 0x00453728 StaticShape::markShapeDamagedOnce
// This notification runs once per damaged shape.  The client path creates the first
// fire locally, schedules the other two effects, then invokes structure::onDisabled.
void StaticShape::markShapeDamagedOnce()
{
   if( m_burning || !manager )
      return;

   m_burning = true;
   setShapeFlag( SSDamageEffectsActiveFlag );

   SimManager *server = SimGame::get()->getManager( SimGame::SERVER );
   if( manager == server )
   {
      if( m_currentDamage < m_sustainableDamage )
         postShapeDamageEvent();
      return;
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
   {
      if( m_fireEffectTags[ 0 ] != 0 )
         lookupFireEffect( 1 );
      if( m_fireEffectTags[ 1 ] != 0 )
         SimMessageEvent::post( this, manager->getCurrentTime() + (float) m_fireMessageDelays[ 0 ],
                                SS_SHAPEMSG_SPAWN_SLOT_2 );
      if( m_fireEffectTags[ 2 ] != 0 )
         SimMessageEvent::post( this, manager->getCurrentTime() + (float) m_fireMessageDelays[ 1 ],
                                SS_SHAPEMSG_SPAWN_SLOT_3 );
   }

   runStructureScript( 2,
                         &m_structureScripts.hookFunctions[ SSStructureOnDisabled ], m_structureScripts.objectIdText );
}


// Builds one Fire damage event against this object, from this object, and posts it a
// second out. handleDamageEvent's last arm calls this, so the pair is the burn loop: each tick's
// event comes back through handleDamageEvent, which schedules the next while m_burning holds.
void StaticShape::postShapeDamageEvent( void )
{
   SimDamageEvent *ev = new SimDamageEvent;

   // The constructor already sets type, projectileId, mv, origin and team; only the rest is set here.
   ev->damageType    = SimDamageEvent::Fire;
   ev->damageValue   = m_burnDamage;
   ev->collisionInfo = NULL;
   ev->origin        = id;
   ev->mv = Point3F( 0.0f, 0.0f, 0.0f );

   // One second is the burn period.
   ev->time = manager->getTargetTime() + 1.0f;

   // SimManager::postEvent( SimObject*, SimEvent* ), inline: sets the event's address to this
   // object, then posts through the manager's virtual postEvent( event, false ).
   manager->postEvent( this, ev );

}

//@WRITTEN 0x004539e4 StaticShape::postBlastIfDamageThresholdMet
// The normalized accumulated-damage threshold is inclusive at 1.0; this builds the
// scratch 0x433 damage event and sends it through the shared original blast implementation.
void StaticShape::postBlastIfDamageThresholdMet()
{
   if( !( m_blastDamage >= 1.0f ) )
      return;

   // The event is a stack local that never posts; applyBlastInRadius hands it to each candidate.
   // Only the damage, its type and the origin are set; the constructor supplies the rest.
   SimDamageEvent event;
   event.origin = -1;
   event.damageType = SimDamageEvent::Fire;
   event.damageValue = m_blastDamage;

   applyBlastInRadius( &getTransform().p, Point3F( 0.0f, 0.0f, 0.0f ), gProjectileBlastMask,
                       shapeInstance->getShape().fRadius * 1.5f, 1000.0f, &event, -1, manager );
}

// The mission editor's field list for a static shape: names, team, script class, visibility, the
// SimTSShape part in the middle (Parent), then the collision, targeting, shadow, fire, debris and
// explosion items.  inspectRead stores what it reads straight into the shape (the display-name
// items go through setDisplayName and setPreferredDisplayName); inspectWrite has the same order.
//@WRITTEN 0x00453ad4 StaticShape::inspectRead
void StaticShape::inspectRead( Inspect *insp )
{
   Bool listDefines;
   char shortName[ 512 ];
   insp->read( IDITG_SHORTNAME, shortName );
   setDisplayName( shortName );
   char longName[ 512 ];
   insp->read( IDITG_LONGNAME, longName );
   setPreferredDisplayName( longName );

   teamMask = insp->readFieldTemplateHeader();

   char scriptClass[ Inspect::MAX_STRING_LEN + 1 ];
   insp->read( IDCOMEDIT_ITG_CLASSNAME, scriptClass );
   delete [] (char *) m_structureScripts.className;
   m_structureScripts.className = shapeStrNew( scriptClass );

   insp->read( IDITG_VISIBLE, m_v5FlagA );
   insp->read( IDITG_SENSORABLE, m_v5FlagB );
   insp->readDivider();
   Parent::inspectRead( insp );
   m_explosionTag = 0;
   insp->readDivider();
   insp->read( IDITG_SHAPECOLLFACES, m_shapeCollFaces );
   insp->read( IDITG_HULKFROM, m_hulkFrom );
   insp->read( IDITG_HULKCOLLFACES, m_hulkCollFaces );
   insp->read( IDITG_ISSHAPETRANSPARENT, m_isShapeTransparent );
   insp->read( IDITG_DISABLECOLLISIONS, m_disableCollision );

   Bool targetable;
   insp->read( IDITG_TARGETABLE, targetable );
   insp->read( IDITG_TARGETPRIORITY, m_replicatedValue );
   insp->readDivider();
   if( m_hulkFrom )
      setHulkName( 0 );
   if( targetable )
      type.set( SSTargetableObjectType );
   else
      type.clear( SSTargetableObjectType );

   insp->read( IDITG_DRAWSHADOW, m_drawShadow );
   insp->read( IDITG_SHADOWPERIOD, m_shadowMinUpdateInterval );
   insp->readDivider();
   insp->read( IDITG_DODEBRIS, m_debrisEnabled );
   insp->read( IDITG_FIREDAMAGETHRESH, m_damageThreshold );
   insp->read( IDITG_FIREDAMAGERATE, m_burnDamage );
   insp->read( IDITG_FIRENOANIM, m_fireNoAnim );
   insp->readDivider();
   insp->read( IDITG_EXPLODEIMPULSE, m_debrisOutwardImpulse );
   insp->read( IDITG_IMPULSEOFFSET, m_debrisSpawnOffset );
   insp->read( IDITG_DEBRISTIMEOUT, m_debrisDuration );
   insp->read( IDITG_DEBRISFALLTHRU, m_debrisSettingsThreshold );
   insp->read( IDITG_DEBRIS_EXP_PROB, m_debrisExplodeProbability );
   insp->read( IDITG_DEBRIS_ELASTIC, m_debrisElasticity );
   insp->read( IDITG_DEBRIS_SINK, m_debrisSinkDepth );
   insp->readDivider();
   insp->read( IDITG_BLAST, m_blastDamage );

   insp->read( IDITG_SSP_EXPLOSIONTAG, &listDefines, (Inspect::IString) 0, m_explosionEffectTags[ 0 ] );
   insp->read( IDITG_EXPOFFSET, m_pointA0 );
   insp->read( IDITG_EXPTIME, m_floatsA[ 0 ] );
   insp->read( IDITG_SSP_EXPLOSIONTAG, &listDefines, (Inspect::IString) 0, m_explosionEffectTags[ 1 ] );
   insp->read( IDITG_EXPOFFSET, m_pointA1 );
   insp->read( IDITG_EXPTIME, m_floatsA[ 1 ] );
   insp->read( IDITG_SSP_EXPLOSIONTAG, &listDefines, (Inspect::IString) 0, m_explosionEffectTags[ 2 ] );
   insp->read( IDITG_EXPOFFSET, m_pointA2 );
   insp->read( IDITG_EXPTIME, m_floatsA[ 2 ] );
   insp->readDivider();

   insp->read( IDITG_FIRETAG, &listDefines, (Inspect::IString) 0, m_fireEffectTags[ 0 ] );
   insp->read( IDITG_FIREOFFSET, m_fireOffset0 );
   insp->read( IDITG_FIREDURATION, m_fireDurations[ 0 ] );
   insp->read( IDITG_FIRETAG, &listDefines, (Inspect::IString) 0, m_fireEffectTags[ 1 ] );
   insp->read( IDITG_FIREOFFSET, m_fireOffset1 );
   insp->read( IDITG_FIREDURATION, m_fireDurations[ 1 ] );
   insp->read( IDITG_FIRETIME, m_fireMessageDelays[ 0 ] );
   insp->read( IDITG_FIRETAG, &listDefines, (Inspect::IString) 0, m_fireEffectTags[ 2 ] );
   insp->read( IDITG_FIREOFFSET, m_fireOffset2 );
   insp->read( IDITG_FIREDURATION, m_fireDurations[ 2 ] );
   insp->read( IDITG_FIRETIME, m_fireMessageDelays[ 1 ] );

   setMaskBits( NetMaskDebris | NetMaskStateFlags );
   // The priority clamped to 0..15, both bounds spelled as expression macros (the field is re-read in each arm).
   m_replicatedValue = SS_SHAPE_MAX( SS_SHAPE_MIN( m_replicatedValue, SS_SHAPE_PRIORITY_MAX ), 0 );
   refreshCollisionLevel();
   selectShadowImageShape();
}

//@WRITTEN 0x004544cc StaticShape::inspectWrite
void StaticShape::inspectWrite( Inspect *insp )
{
   m_explosionTag = 0;

   if( displayNameTag )
   {
      const char *name = SimTagDictionary::getDefineString( manager, displayNameTag );
      if( !name )
         insp->write( IDITG_SHORTNAME, "" );
      else
      {
         char text[ 512 ];
         strcpy( text, name );
         insp->write( IDITG_SHORTNAME, text );
      }
   }
   else if( !displayNameText )
      insp->write( IDITG_SHORTNAME, "" );
   else
      insp->write( IDITG_SHORTNAME, displayNameText );

   if( preferredDisplayNameTag )
   {
      // Original: no null test on the dictionary answer.
      const char *name = SimTagDictionary::getDefineString( manager, preferredDisplayNameTag );
      char text[ 512 ];
      strcpy( text, name );
      insp->write( IDITG_LONGNAME, text );
   }
   else if( !preferredDisplayNameText )
      insp->write( IDITG_LONGNAME, "" );
   else
      insp->write( IDITG_LONGNAME, preferredDisplayNameText );

   insp->writeFieldTemplateBlock( teamMask );
   insp->write( IDCOMEDIT_ITG_CLASSNAME, (Inspect::IString) m_structureScripts.className );
   insp->write( IDITG_VISIBLE, m_v5FlagA );
   insp->write( IDITG_SENSORABLE, m_v5FlagB );
   insp->writeDivider();
   Parent::inspectWrite( insp );
   Bool targetable = ( (UInt32) type & SSTargetableObjectType ) != 0;
   insp->writeDivider();
   insp->write( IDITG_SHAPECOLLFACES, m_shapeCollFaces );
   insp->write( IDITG_HULKFROM, m_hulkFrom );
   insp->write( IDITG_HULKCOLLFACES, m_hulkCollFaces );
   insp->write( IDITG_ISSHAPETRANSPARENT, m_isShapeTransparent );
   insp->write( IDITG_DISABLECOLLISIONS, m_disableCollision );
   insp->write( IDITG_TARGETABLE, targetable );
   insp->write( IDITG_TARGETPRIORITY, m_replicatedValue );
   insp->writeDivider();
   insp->write( IDITG_DRAWSHADOW, m_drawShadow );
   insp->write( IDITG_SHADOWPERIOD, m_shadowMinUpdateInterval );
   insp->writeDivider();
   insp->write( IDITG_DODEBRIS, m_debrisEnabled );
   insp->write( IDITG_FIREDAMAGETHRESH, m_damageThreshold );
   insp->write( IDITG_FIREDAMAGERATE, m_burnDamage );
   insp->write( IDITG_FIRENOANIM, m_fireNoAnim );
   insp->writeDivider();
   insp->write( IDITG_EXPLODEIMPULSE, m_debrisOutwardImpulse );
   insp->write( IDITG_IMPULSEOFFSET, m_debrisSpawnOffset );
   insp->write( IDITG_DEBRISTIMEOUT, m_debrisDuration );
   insp->write( IDITG_DEBRISFALLTHRU, m_debrisSettingsThreshold );
   insp->write( IDITG_DEBRIS_EXP_PROB, m_debrisExplodeProbability );
   insp->write( IDITG_DEBRIS_ELASTIC, m_debrisElasticity );
   insp->write( IDITG_DEBRIS_SINK, m_debrisSinkDepth );
   insp->writeDivider();
   insp->write( IDITG_BLAST, m_blastDamage );

   insp->write( IDITG_SSP_EXPLOSIONTAG, true, "IDDTS_EXP*", m_explosionEffectTags[ 0 ] );
   insp->write( IDITG_EXPOFFSET, m_pointA0 );
   insp->write( IDITG_EXPTIME, m_floatsA[ 0 ] );
   insp->write( IDITG_SSP_EXPLOSIONTAG, true, "IDDTS_EXP*", m_explosionEffectTags[ 1 ] );
   insp->write( IDITG_EXPOFFSET, m_pointA1 );
   insp->write( IDITG_EXPTIME, m_floatsA[ 1 ] );
   insp->write( IDITG_SSP_EXPLOSIONTAG, true, "IDDTS_EXP*", m_explosionEffectTags[ 2 ] );
   insp->write( IDITG_EXPOFFSET, m_pointA2 );
   insp->write( IDITG_EXPTIME, m_floatsA[ 2 ] );
   insp->writeDivider();

   insp->write( IDITG_FIRETAG, true, "IDDTS_FLAME*", m_fireEffectTags[ 0 ] );
   insp->write( IDITG_FIREOFFSET, m_fireOffset0 );
   insp->write( IDITG_FIREDURATION, m_fireDurations[ 0 ] );
   insp->write( IDITG_FIRETAG, true, "IDDTS_FLAME*", m_fireEffectTags[ 1 ] );
   insp->write( IDITG_FIREOFFSET, m_fireOffset1 );
   insp->write( IDITG_FIREDURATION, m_fireDurations[ 1 ] );
   insp->write( IDITG_FIRETIME, m_fireMessageDelays[ 0 ] );
   insp->write( IDITG_FIRETAG, true, "IDDTS_FLAME*", m_fireEffectTags[ 2 ] );
   insp->write( IDITG_FIREOFFSET, m_fireOffset2 );
   insp->write( IDITG_FIREDURATION, m_fireDurations[ 2 ] );
   insp->write( IDITG_FIRETIME, m_fireMessageDelays[ 1 ] );
}

//@WRITTEN 0x004550a4 StaticShape::onSimEditEvent
bool StaticShape::onSimEditEvent( const SimEditEvent *event )
{
   m_stateByte608 = (UInt8) event->state;
   m_structureScripts.refreshPending = true;
   return true;
}

// 684 bytes, the 0x402 arm.  Queues the embedded shadow render image for the frame:
// stamps its transform and haze, advances the animation threads, sets the shape's detail scale, arms
// the cast-shadow pass when shadows are on, and sorts by distance from the camera.
//@WRITTEN 0x004550b8 StaticShape::buildRenderImageAndShadow
bool StaticShape::buildRenderImageAndShadow( SimRenderQueryImage *query )
{
   if( !m_v5FlagA )
      return false;
   if( shadowRenderImage.shape )
   {
      const Int32 imageIndex = query->count++;
      query->image[ imageIndex ] = &shadowRenderImage;
      shadowRenderImage.transform = getTransform();

      SimContainer *parentContainer = getContainer();
      if( parentContainer )
         shadowRenderImage.hazeValue =
            parentContainer->getHazeValue( *query->renderContext, shadowRenderImage.transform.p );

      const bool destroyed = testShapeFlag( SFIsDestroyed );
      if( !destroyed && getCurrNumAnimations() > 0 && getPlayingAnimations() != 0 &&
          ( !m_burning || !m_fireNoAnim ) )
      {
         const SimTime now = manager->getCurrentTime();
         for( Int32 i = 0; i < getCurrNumAnimations(); i++ )
         {
            Part &part = m_parts[ i ];
            const UInt8 playing = ( ( 1 << i ) & getPlayingAnimations() ) != 0;
            if( playing == 1 )
            {
               if( part.m_flag )
                  part.m_thread->AdvanceTime( now - part.m_animationTime );
               else
                  part.m_thread->AdvanceTime( part.m_animationTime - now );
               part.m_animationTime = now;
            }
         }
      }

      shapeInstance->setDetailScaleRecursive( ssSceneryShadowShapeDetailScale );

      if( SimPlanet::shadows && m_drawShadow && !IsEqual( ssSceneryShadowSize, 0.0f ) )
      {
         if( !shadowRenderImage.shadowSettings.cacheProjection )
         {
            shadowRenderImage.shadowSettings.cacheProjection = true;
            shadowRenderImage.shadowSettings.recacheProjection = true;
         }
         shadowRenderImage.castShadow = true;
         shadowRenderImage.shadowDetailScale = ssSceneryShadowSize;
         shadowRenderImage.lightDirection = SimPlanet::shadowDirection;
         shadowRenderImage.itype = SimRenderImage::Translucent;
         if( !shadowRenderImage.root )
            shadowRenderImage.root = findObject( manager, SimRootContainerId, shadowRenderImage.root );
         shadowRenderImage.preRenderShadow( *query->renderContext, manager->getCurrentTime() );
      }
      else
         shadowRenderImage.castShadow = false;

      TS::Camera *camera = query->renderContext->getCamera();
      const float nearDistance = camera->getNearDist();
      Point3F cameraPoint;
      m_Point3F_TMat3F_mul( &shadowRenderImage.transform.p, &camera->getTWC(), &cameraPoint );
      shadowRenderImage.sortValue = ( cameraPoint.y <= nearDistance )
         ? 0.99f
         : nearDistance / cameraPoint.y;
   }
   return true;
}

// 412 bytes, the 0x407 arm.  Offers the collision image: refused (count 0, no image) unless
// the visibility flag and the state flags allow it and the image holds a shape; otherwise stamps the
// image's level, bounds and transform, advances the animation threads and animates the detail.
//@WRITTEN 0x00455364 StaticShape::buildCollisionImageAndAdvanceThreads
bool StaticShape::buildCollisionImageAndAdvanceThreads( SimCollisionImageQuery *query )
{
   if( ( ( m_v5FlagA && !m_disableCollision ) || m_stateByte608 ) && collisionImage.shapeInst )
   {
      query->count = 1;
      query->image[ 0 ] = &collisionImage;
      if( query->detail == SimCollisionImageQuery::High || collisionImage.shapeInst == shapeInstance )
         collisionImage.collisionLevel = SimCollisionTS3Image::CollideFaces;
      else
         collisionImage.collisionLevel = SimCollisionTS3Image::CollideBBox;
      collisionImage.bbox = getBoundingBox();
      collisionImage.transform = getTransform();

      const bool destroyed = testShapeFlag( SFIsDestroyed );
      if( !destroyed && getCurrNumAnimations() > 0 && getPlayingAnimations() != 0 &&
          ( !m_burning || !m_fireNoAnim ) )
      {
         const SimTime now = manager->getCurrentTime();
         for( Int32 i = 0; i < getCurrNumAnimations(); i++ )
         {
            Part &part = m_parts[ i ];
            const UInt8 playing = ( ( 1 << i ) & getPlayingAnimations() ) != 0;
            if( playing == 1 )
            {
               if( part.m_flag )
                  part.m_thread->AdvanceTime( now - part.m_animationTime );
               else
                  part.m_thread->AdvanceTime( part.m_animationTime - now );
               part.m_animationTime = now;
            }
         }
      }

      collisionImage.shapeInst->animateDetail( collisionImage.collisionDetail );
   }
   else
   {
      query->count = 0;
      query->image[ 0 ] = 0;
      return false;
   }
   return true;
}

// base image construction, derived primary/secondary vptrs, owner=null, itype=0.
// buildExpandedBounds obtains a terrain-light sample.
StaticShape::SSRenderImage::SSRenderImage()
{
   owner = 0;
   itype = Normal;
}

void StaticShape::SSRenderImage::setShadowDetails( TSRenderContext &rc )
{
   BaseShadowRenderImage::setShadowDetails( rc );
   if( shadowSettings.updateDelta < owner->m_shadowMinUpdateInterval )
      shadowSettings.updateDelta = owner->m_shadowMinUpdateInterval;
   shadowSettings.useFloor = true;
}

// Lighting and camera state bracket the temporary shadow pass; the early no-detail path
// restores both before returning. Shaped like debrisRenderImage::render (simdebris.cpp): scale the
// ambient and first light, render, restore, then the shadow and the debug box.
//@WRITTEN 0x00455574 StaticShape::SSRenderImage::render
void StaticShape::SSRenderImage::render( TS::RenderContext &rc )
{
   TS::SceneLighting *lights = rc.getLights();
   ColorF savedAmbient = lights->getAmbientIntensity();
   ColorF ambient = savedAmbient;
   ambient *= shadowLightingScale;
   lights->setAmbientIntensity( ambient );

   ColorF savedLight;
   if( lights->size() > 0 )
   {
      TS::Light *light = (*lights)[ 0 ];
      savedLight.set( light->fLight.fRed, light->fLight.fGreen, light->fLight.fBlue );
      ColorF scaledLight = savedLight;
      scaledLight *= shadowLightingScale;
      light->setIntensity( scaledLight );
   }

   transform.flags |= 2;
   rc.getCamera()->pushTransform( transform );

   if( gSSCollisionDetail )
   {
      owner->shapeInstance->pushDetailLevelRecursive();
      owner->shapeInstance->resetDamageMaterialsRecursive( true );
   }
   else
   {
      Int32 selectedDetail;
      if( owner->shapeInstance == shape )
         selectedDetail = owner->shapeInstance->selectDetailForProjectionRecursive( rc, -1, -1 );
      else
         selectedDetail = shape->selectDetail( rc, -1, -1 );

      if( selectedDetail == -1 )
      {
         rc.getCamera()->popTransform();
         lights->setAmbientIntensity( savedAmbient );
         if( lights->size() > 0 )
            (*lights)[ 0 ]->setIntensity( savedLight );
         return;
      }
   }

   shape->setPerspectiveScale( ssSceneryShadowPerspectiveScale ); // DAT_006cd878
   shape->animate();
   shape->render( rc );
   rc.getCamera()->popTransform();

   lights->setAmbientIntensity( savedAmbient );
   if( lights->size() > 0 )
      (*lights)[ 0 ]->setIntensity( savedLight );

   if( castShadow && !IsEqual( shadowDetailScale, 0.0f ) )
      BaseShadowRenderImage::drawShadow( rc );

   if( gSSCollisionDetail )
   {
      owner->shapeInstance->popDetailLevelRecursive();
      owner->shapeInstance->selectSkinMaterialsRecursive();
   }

   if( SimShape::getDrawShapeBBox() == true )
   {
      TS::PointArray *points = rc.getPointArray();
      Point3F corners[ 8 ];
      Box3F box = owner->getBoundingBox();
      corners[ 0 ].set( box.fMin.x, box.fMin.y, box.fMin.z );
      corners[ 1 ].set( box.fMin.x, box.fMax.y, box.fMin.z );
      corners[ 2 ].set( box.fMin.x, box.fMax.y, box.fMax.z );
      corners[ 3 ].set( box.fMin.x, box.fMin.y, box.fMax.z );
      corners[ 4 ].set( box.fMax.x, box.fMin.y, box.fMin.z );
      corners[ 5 ].set( box.fMax.x, box.fMax.y, box.fMin.z );
      corners[ 6 ].set( box.fMax.x, box.fMax.y, box.fMax.z );
      corners[ 7 ].set( box.fMax.x, box.fMin.y, box.fMax.z );

      points->reset();
      const Int32 first = points->addPoints( 8, corners );
      rc.getSurface()->setFillColor( CollisionBoundsColor );
      points->drawLine( first, first + 1, CollisionBoundsColor );
      points->drawLine( first + 1, first + 2, CollisionBoundsColor );
      points->drawLine( first + 2, first + 3, CollisionBoundsColor );
      points->drawLine( first + 3, first, CollisionBoundsColor );
      points->drawLine( first + 4, first + 5, CollisionBoundsColor );
      points->drawLine( first + 5, first + 6, CollisionBoundsColor );
      points->drawLine( first + 6, first + 7, CollisionBoundsColor );
      points->drawLine( first + 7, first + 4, CollisionBoundsColor );
      points->drawLine( first, first + 4, CollisionBoundsColor );
      points->drawLine( first + 1, first + 5, CollisionBoundsColor );
      points->drawLine( first + 2, first + 6, CollisionBoundsColor );
      points->drawLine( first + 3, first + 7, CollisionBoundsColor );
   }
}

// Walks the touch list's pairs, comparing each toucher's owning client id with the
// key; the end pointer is recomputed from the live count on every step.
//@WRITTEN 0x00455d20 shapeHasPairWithKey
static bool shapeHasPairWithKey( const StaticShape *shape, Int32 key )
{
   for( const Targeteur *p = shape->m_trackedObjects.begin();
        p != shape->m_trackedObjects.end(); p++ )
      if( key == p->type )
         return true;
   return false;
}

//@ 0x00455d54
Int32 indexOfIdInTrackedObjects( SimObject *object, Int32 id )
{
   Int32 i = 0;
   const Targeteur *pair = ( (StaticShape *) object )->m_trackedObjects.begin();

   for( ; i < ( (StaticShape *) object )->m_trackedObjects.size(); i++, pair++ )
      if( pair->id == id )
         return i;

   return -1;
}


//@WRITTEN 0x00455d78 StaticShape::getDisplayName
const char * __fastcall StaticShape::getDisplayName( Int32 viewerTeamMask ) const
{
   if( viewerTeamMask == -1 || maskTeamsFriendly( (UInt8) viewerTeamMask, teamMask ) ||
       m_forcePreferredDisplayName )
   {
      if( preferredDisplayNameText )
         return preferredDisplayNameText;
      if( preferredDisplayNameTag > 0 )
         return SimTagDictionary::getString( preferredDisplayNameTag );
   }

   if( displayNameText )
      return displayNameText;
   if( displayNameTag > 0 )
      return SimTagDictionary::getString( displayNameTag );

   if( getType().mask() & TurretTypeMask )
   {
      UInt8 team = teamMask;
      switch( team )
      {
         case TeamMaskYellow:  return SimTagDictionary::getString( IDSTR_YELLOW_TURRET );
         case TeamMaskBlue:  return SimTagDictionary::getString( IDSTR_BLUE_TURRET );
         case TeamMaskRed:  return SimTagDictionary::getString( IDSTR_RED_TURRET );
         case TeamMaskPurple:  return SimTagDictionary::getString( IDSTR_PURPLE_TURRET );
         default: return SimTagDictionary::getString( IDSTR_TURRET );
      }
   }
   return NULL;
}

// The mirror of unpackUpdate; what goes on the wire depends on the update mask bits: the part
// flags, the part threads, the state flags and so on.
//@WRITTEN 0x00455e74 StaticShape::packUpdate
DWORD StaticShape::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   const bool initial  = ( mask & NetMaskInitial ) != 0;
   const bool partBits = ( mask & NetMaskPartFlags ) != 0;

   DWORD partialMask = Parent::packUpdate( gm, mask, stream );
   if( initial )
      partialMask |= mask & NetMaskPartThreads;

   if( stream->writeFlag( partBits ) )
      for( int i = 0; i < NumParts; i++ )
         stream->writeFlag( m_parts[i].m_flag );

   if( stream->writeFlag( ( mask & NetMaskPartThreads ) != 0 ) )
   {
      DWORD bit = NetMaskPartThread0;
      for( int i = 0; i < NumParts; i++ )
      {
         if( stream->writeFlag( ( mask & bit ) != 0 && m_parts[i].m_thread != 0 ) )
            stream->writeFloat(
               ( (TS::ShapeInstance::Thread *) m_parts[i].m_thread )->getPosition(), 8 );
         bit <<= 1;
      }
   }

   if( stream->writeFlag( ( mask & NetMaskStateFlags ) != 0 ) )
   {
      stream->writeFlag( m_shapeCollFaces );
      stream->writeFlag( m_hulkCollFaces );
      stream->writeFlag( m_isShapeTransparent );
      stream->writeFlag( m_disableCollision );
      stream->writeFlag( m_drawShadow );
      float stateValue = m_shadowMinUpdateInterval;
      stream->write( sizeof( stateValue ), &stateValue );
   }

   if( stream->writeFlag( ( mask & NetMaskHulkFlags ) != 0 ) )
   {
      stream->writeFlag( m_fireNoAnim );
      stream->writeFlag( m_hulkFrom );
   }

   if( stream->writeFlag( ( mask & NetMaskTeam ) != 0 ) )
      stream->writeInt( teamMask, 4 );

   if( ( mask & NetMaskVisibility ) != 0
       && m_sustainableDamage > 0.0f
       && shapeHasPairWithKey( this,
                                 (Int32) gm->getOwner()->getId() ) )
   {
      stream->writeFlag( true );
      stream->writeInt( (Int32) ( m_currentDamage / m_sustainableDamage
                                  * SS_DAMAGE_PACK_SCALE + SS_DAMAGE_PACK_BIAS ), 8 );
   }
   else
      stream->writeFlag( false );

   stream->writeFlag( m_v5FlagB );
   stream->writeFlag( m_v5FlagA );
   stream->writeFlag( ( type.mask() & SSTargetableObjectType ) != 0 );
   stream->writeInt( m_replicatedValue, 4 );

   if( stream->writeFlag( ( mask & NetMaskDisplayNames ) != 0 ) )
   {
      if( stream->writeFlag( displayNameText != 0 && displayNameTag == 0 ) )
      {
         Int32 len = (Int32) strlen( displayNameText );
         Int32 lenCopy = len;
         stream->write( sizeof( lenCopy ), &lenCopy );
         stream->write( len, displayNameText );
      }
      else
      {
         Int32 tag = displayNameTag;
         stream->write( sizeof( tag ), &tag );
      }

      if( stream->writeFlag( preferredDisplayNameText != 0 && preferredDisplayNameTag == 0 ) )
      {
         Int32 len = (Int32) strlen( preferredDisplayNameText );
         Int32 lenCopy = len;
         stream->write( sizeof( lenCopy ), &lenCopy );
         stream->write( len, preferredDisplayNameText );
      }
      else
      {
         Int32 tag = preferredDisplayNameTag;
         stream->write( sizeof( tag ), &tag );
      }
   }

   if( stream->writeFlag( ( mask & NetMaskDebris ) != 0 ) )
   {
      if( stream->writeFlag( m_debrisEnabled ) )
      {
         stream->writeSignedInt( (Int32) m_debrisOutwardImpulse, 15 );
         if( stream->writeFlag( m_debrisSpawnOffset.x != 0.0f
                                || m_debrisSpawnOffset.y != 0.0f
                                || m_debrisSpawnOffset.z != 0.0f ) )
         {
            stream->writeSignedInt( (Int32) m_debrisSpawnOffset.x, 10 );
            stream->writeSignedInt( (Int32) m_debrisSpawnOffset.y, 10 );
            stream->writeSignedInt( (Int32) m_debrisSpawnOffset.z, 10 );
         }
         stream->writeInt( (Int32) m_debrisDuration, 12 );
         stream->writeFloat( m_debrisSettingsThreshold, 8 );
         stream->writeFloat( m_debrisExplodeProbability, 8 );
         stream->writeFloat( m_debrisElasticity * 0.5f, 8 );
         stream->writeInt( (Int32) m_debrisSinkDepth, 8 );
      }

      if( stream->writeFlag( m_explosionEffectTags[0] > 0 ) )
      {
         stream->writeInt( m_explosionEffectTags[0], 32 );
         stream->writeSignedInt( (Int32) m_pointA0.x, 10 );
         stream->writeSignedInt( (Int32) m_pointA0.y, 10 );
         stream->writeSignedInt( (Int32) m_pointA0.z, 10 );
         stream->writeInt( (Int32) m_floatsA[0], 12 );
      }
      if( stream->writeFlag( m_explosionEffectTags[1] > 0 ) )
      {
         stream->writeInt( m_explosionEffectTags[1], 32 );
         stream->writeSignedInt( (Int32) m_pointA1.x, 10 );
         stream->writeSignedInt( (Int32) m_pointA1.y, 10 );
         stream->writeSignedInt( (Int32) m_pointA1.z, 10 );
         stream->writeInt( (Int32) m_floatsA[1], 12 );
      }
      if( stream->writeFlag( m_explosionEffectTags[2] > 0 ) )
      {
         stream->writeInt( m_explosionEffectTags[2], 32 );
         stream->writeSignedInt( (Int32) m_pointA2.x, 10 );
         stream->writeSignedInt( (Int32) m_pointA2.y, 10 );
         stream->writeSignedInt( (Int32) m_pointA2.z, 10 );
         stream->writeInt( (Int32) m_floatsA[2], 12 );
      }
      if( stream->writeFlag( m_fireEffectTags[0] > 0 ) )
      {
         stream->writeInt( m_fireEffectTags[0], 32 );
         stream->writeSignedInt( (Int32) m_fireOffset0.x, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset0.y, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset0.z, 10 );
         stream->writeInt( m_fireDurations[0], 12 );
      }
      if( stream->writeFlag( m_fireEffectTags[1] > 0 ) )
      {
         stream->writeInt( m_fireEffectTags[1], 32 );
         stream->writeSignedInt( (Int32) m_fireOffset1.x, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset1.y, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset1.z, 10 );
         stream->writeInt( m_fireDurations[1], 12 );
         stream->writeInt( m_fireMessageDelays[0], 12 );
      }
      if( stream->writeFlag( m_fireEffectTags[2] > 0 ) )
      {
         stream->writeInt( m_fireEffectTags[2], 32 );
         stream->writeSignedInt( (Int32) m_fireOffset2.x, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset2.y, 10 );
         stream->writeSignedInt( (Int32) m_fireOffset2.z, 10 );
         stream->writeInt( m_fireDurations[2], 12 );
         stream->writeInt( m_fireMessageDelays[1], 12 );
      }
   }

   return partialMask;
}

// A different encoding of an overlapping field set, not a second copy of `read`: `read` takes raw
// bytes from a mission file, this takes signed and unsigned ints and floats from a bit stream.
//@WRITTEN 0x004566b0 StaticShape::unpackUpdate
void StaticShape::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   Parent::unpackUpdate( gm, stream );

   // Mask 0x10 on the writer: one flag gates a run of eight. Every readFlag below is
   // BitStream::readFlag inlined.
   if( stream->readFlag() )
      for( int i = 0; i < NumParts; i++ )
         m_parts[i].m_flag = stream->readFlag();

   // Mask 0x7f800: the same eight elements again; readFloat(8), then SetPosition on the thread
   // when it is non-null.
   if( stream->readFlag() )
      for( int i = 0; i < NumParts; i++ )
         if( stream->readFlag() )
         {
            const float pos = stream->readFloat( 8 );
            if( m_parts[i].m_thread != 0 )
               ( (TS::ShapeInstance::Thread *) m_parts[i].m_thread )->SetPosition( pos );
         }

   // Mask 0x40: the flag is compared equal to true.
   if( stream->readFlag() == true )
   {
      m_shapeCollFaces = stream->readFlag();
      m_hulkCollFaces = stream->readFlag();
      m_isShapeTransparent = stream->readFlag();
      m_disableCollision = stream->readFlag();
      // With a manager, these update the embedded collision-image mode and choose the image's
      // current shape/transform. Neither helper consumes stream bits.
      if( manager )
      {
         refreshCollisionLevel();
         selectShadowImageShape();
      }
      m_drawShadow  = stream->readFlag();
      float *interval = &m_shadowMinUpdateInterval;
      stream->read( 4, interval );
   }

   // Mask 0x400: one flag gating two.
   const bool damageFlagsPresent = stream->readFlag();
   if( damageFlagsPresent )
   {
      m_fireNoAnim = stream->readFlag();
      m_hulkFrom = stream->readFlag();
   }

   // Mask 0x80000: four bits, into the same byte `read` fills with read(1,..).
   if( stream->readFlag() )
      teamMask = (UInt8) stream->readInt( 4 );

   // The damage flag: readInt(8) times the ten-byte 1/254 into m_currentDamage. Then the material
   // ladder: destroyed -> 3, >= 0.66f -> 2, >= 0.33f -> 1, else 0; exactly one
   // applyDamageMaterialOverride runs.
   if( stream->readFlag() )
   {
      m_currentDamage = damageFromNetByte( stream->readInt( 8 ) );
      if( getIsDestroyed() )
         applyDamageMaterialOverride( SS_DAMAGE_MAT_DESTROYED );
      else if( m_currentDamage >= SS_DAMAGE_THRESHOLD_HEAVY )
         applyDamageMaterialOverride( SS_DAMAGE_MAT_HEAVY );
      else if( m_currentDamage >= SS_DAMAGE_THRESHOLD_LIGHT )
         applyDamageMaterialOverride( SS_DAMAGE_MAT_LIGHT );
      else
         applyDamageMaterialOverride( SS_DAMAGE_MAT_NONE );
   }

   m_v5FlagB = stream->readFlag();
   m_v5FlagA = stream->readFlag();

   // Sets or clears bit 0x10000 of SimObject::type.
   if( stream->readFlag() )
      type.set( SSTargetableObjectType );
   else
      type.clear( SSTargetableObjectType );

   m_replicatedValue = stream->readInt( 4 );

   // Mask 0x100: each string is an alternative to its tag, not an addition:
   //   flag set   -> read(4, &len); if len > 0 { delete[] old; new char[len+1]; read(len); NUL }
   //   flag clear -> read(4, &tag)
   if( stream->readFlag() )
   {
      if( stream->readFlag() )
      {
         Int32 len;
         stream->read( &len );
         if( len > 0 && stream->checkBytesLeft( len ) )   // stable build: a length the packet holds
         {
            delete [] displayNameText;
            displayNameText = new char[ len + 1 ];
            stream->read( len, displayNameText );
            displayNameText[ len ] = 0;
         }
      }
      else
         stream->read( &displayNameTag );

      if( stream->readFlag() )
      {
         Int32 len;
         stream->read( &len );
         if( len > 0 && stream->checkBytesLeft( len ) )   // stable build: a length the packet holds
         {
            delete [] preferredDisplayNameText;
            preferredDisplayNameText = new char[ len + 1 ];
            stream->read( len, preferredDisplayNameText );
            preferredDisplayNameText[ len ] = 0;
         }
      }
      else
         stream->read( &preferredDisplayNameTag );
   }

   // Mask 0x200: one flag gates everything that follows, the debris group and all six slots.
   // Inside it, m_debrisEnabled gates the whole debris group, the spawn-offset triple is zeroed on
   // its own flag's else, and the elasticity arrives halved: `readFloat ; fmul 2.0f`.
   if( stream->readFlag() )
   {
      m_debrisEnabled = stream->readFlag();
      if( m_debrisEnabled )
      {
         m_debrisOutwardImpulse = (float) stream->readSignedInt( 15 );

         if( stream->readFlag() )
         {
            m_debrisSpawnOffset.x = (float) stream->readSignedInt( 10 );
            m_debrisSpawnOffset.y = (float) stream->readSignedInt( 10 );
            m_debrisSpawnOffset.z = (float) stream->readSignedInt( 10 );
         }
         else
            m_debrisSpawnOffset.set( 0, 0, 0 );

         m_debrisDuration = (float) stream->readInt( 12 );
         m_debrisSettingsThreshold = stream->readFloat( 8 );
         m_debrisExplodeProbability = stream->readFloat( 8 );
         m_debrisElasticity = stream->readFloat( 8 ) * 2.0f;
         m_debrisSinkDepth = (float) stream->readInt( 8 );
      }

      // Six slots, each behind its own flag: tag (32), x, y, z (signed 10), value (12), and on
      // the last two a second 12-bit value. The else zeroes the tag. Slots 0..2 convert the
      // value to float, 3..5 store it raw.
      if( stream->readFlag() )
      {
         m_explosionEffectTags[0]     = stream->readInt( 32 );
         m_pointA0.x = (float) stream->readSignedInt( 10 );
         m_pointA0.y = (float) stream->readSignedInt( 10 );
         m_pointA0.z = (float) stream->readSignedInt( 10 );
         m_floatsA[0]   = (float) stream->readInt( 12 );
      }
      else
         m_explosionEffectTags[0] = 0;

      if( stream->readFlag() )
      {
         m_explosionEffectTags[1]    = stream->readInt( 32 );
         m_pointA1.x = (float) stream->readSignedInt( 10 );
         m_pointA1.y = (float) stream->readSignedInt( 10 );
         m_pointA1.z = (float) stream->readSignedInt( 10 );
         m_floatsA[1]   = (float) stream->readInt( 12 );
      }
      else
         m_explosionEffectTags[1] = 0;

      if( stream->readFlag() )
      {
         m_explosionEffectTags[2]    = stream->readInt( 32 );
         m_pointA2.x = (float) stream->readSignedInt( 10 );
         m_pointA2.y = (float) stream->readSignedInt( 10 );
         m_pointA2.z = (float) stream->readSignedInt( 10 );
         m_floatsA[2]   = (float) stream->readInt( 12 );
      }
      else
         m_explosionEffectTags[2] = 0;

      if( stream->readFlag() )
      {
         m_fireEffectTags[0]    = stream->readInt( 32 );
         m_fireOffset0.x = (float) stream->readSignedInt( 10 );
         m_fireOffset0.y = (float) stream->readSignedInt( 10 );
         m_fireOffset0.z = (float) stream->readSignedInt( 10 );
         m_fireDurations[0]     = stream->readInt( 12 );
      }
      else
         m_fireEffectTags[0] = 0;

      if( stream->readFlag() )
      {
         m_fireEffectTags[1]    = stream->readInt( 32 );
         m_fireOffset1.x = (float) stream->readSignedInt( 10 );
         m_fireOffset1.y = (float) stream->readSignedInt( 10 );
         m_fireOffset1.z = (float) stream->readSignedInt( 10 );
         m_fireDurations[1]     = stream->readInt( 12 );
         m_fireMessageDelays[0]    = stream->readInt( 12 );
      }
      else
         m_fireEffectTags[1] = 0;

      if( stream->readFlag() )
      {
         m_fireEffectTags[2]     = stream->readInt( 32 );
         m_fireOffset2.x = (float) stream->readSignedInt( 10 );
         m_fireOffset2.y = (float) stream->readSignedInt( 10 );
         m_fireOffset2.z = (float) stream->readSignedInt( 10 );
         m_fireDurations[2]     = stream->readInt( 12 );
         m_fireMessageDelays[1]    = stream->readInt( 12 );
      }
      else
         m_fireEffectTags[2] = 0;
   }

   // A destroyed shape loses type bits 0x10000 and 0x20000.
   if( testShapeFlag( SFIsDestroyed ) )
      type.clear( 0x30000 );
}

// The two bytes after the names in a saved StaticShape: a flag byte, then the slot byte.
enum StaticShapeSaveFlag
{
   SaveFlagDebrisEnabled = 0x01,   // m_debrisEnabled, which gates the debris settings that follow
   SaveFlagHulk67d       = 0x04,   // m_hulkFrom
   SaveFlagHulk67c       = 0x08,   // m_fireNoAnim
   SaveFlagTargetable    = 0x20,
   SaveFlagVersionTag    = 0x80,   // present in every version this reader accepts; clear reads as "Old static shape version"
   SaveFlagWriterMark    = 0x40    // the writer always sets it; the reader never tests it
};

enum StaticShapeSaveSlot
{
   SaveSlotExplosion0 = 0x01,   // each bit: the slot's effect tag is positive, so its group follows
   SaveSlotExplosion1 = 0x02,
   SaveSlotExplosion2 = 0x04,
   SaveSlotFire0      = 0x08,
   SaveSlotFire1      = 0x10,
   SaveSlotFire2      = 0x20
};

// Every one-byte flag is StreamIO::read(bool *).  Each string is the alternative to its tag: with
// the flag set the length and bytes follow and only a positive length replaces the string; with
// it clear the tag follows.  Version 7 adds the shadow interval.
//@WRITTEN 0x004576cc StaticShape::read
Persistent::Base::Error StaticShape::read( StreamIO &sio, int ver, int user )
{
   // The parent (SimTSShape::read) first.
   if( Parent::read( sio, ver, user ) != Ok )
      return ReadError;

   // The first slot's tag is copied from SimShape::m_explosionTag, which SimShape::read just took
   // from the record, before anything is read; write copies it back the other way.
   m_explosionEffectTags[0] = m_explosionTag;
   Int32 version;
   sio.read( sizeof( version ), (void *) &version );

   if( version > 4 )
   {
      sio.read( &m_v5FlagA );
      sio.read( &m_v5FlagB );
   }

   sio.read( &teamMask );
   sio.readCharString( (char **) &m_structureScripts.className );

   sio.read( &m_shapeCollFaces );
   sio.read( &m_hulkCollFaces );
   sio.read( &m_isShapeTransparent );
   sio.read( &m_disableCollision );

   sio.read( &m_replicatedValue );

   bool hasString;
   sio.read( &hasString );
   if( hasString )
   {
      Int32 len;
      sio.read( sizeof( len ), (void *) &len );
      if( len > 0 )
      {
         delete [] displayNameText;
         displayNameText = new char[ len + 1 ];
         sio.read( len, (void *) displayNameText );
         displayNameText[ len ] = 0;
      }
   }
   else
      sio.read( &displayNameTag );

   sio.read( &hasString );
   if( hasString )
   {
      Int32 len;
      sio.read( sizeof( len ), (void *) &len );
      if( len > 0 )
      {
         delete [] preferredDisplayNameText;
         preferredDisplayNameText = new char[ len + 1 ];
         sio.read( len, (void *) preferredDisplayNameText );
         preferredDisplayNameText[ len ] = 0;
      }
   }
   else
      sio.read( &preferredDisplayNameTag );

   // One byte of bits: 0x80 must be set ("Old static shape version"); 0x20 set clears type
   UInt8 bits;
   sio.read( sizeof( bits ), (void *) &bits );
   if( !( bits & SaveFlagVersionTag ) )
   {
      CMDConsole::getLocked()->printf( "Old static shape version" );
      return ReadError;
   }
   if( bits & SaveFlagTargetable )
      type.clear( SSTargetableObjectType );
   else
      type.set( SSTargetableObjectType );

   // The slot byte, read before the three stores and decomposed bit by bit into six bools that
   // each gate one slot. The six tests share one load when it is copied into a UInt8 const first
   // (`sl`); a UInt32 or char copy adds a zero-extend or loses the load.
   UInt8 slots;
   sio.read( sizeof( slots ), (void *) &slots );
   m_debrisEnabled = ( bits & SaveFlagDebrisEnabled ) != 0;
   m_hulkFrom = ( bits & SaveFlagHulk67d ) != 0;
   m_fireNoAnim = ( bits & SaveFlagHulk67c ) != 0;
   const UInt8 sl = slots;
   const bool slot0 = ( sl & SaveSlotExplosion0 ) != 0;
   const bool slot1 = ( sl & SaveSlotExplosion1 ) != 0;
   const bool slot2 = ( sl & SaveSlotExplosion2 ) != 0;
   const bool slot3 = ( sl & SaveSlotFire0 ) != 0;
   const bool slot4 = ( sl & SaveSlotFire1 ) != 0;
   const bool slot5 = ( sl & SaveSlotFire2 ) != 0;

   // The debris flag gates the seven debris fields, in this order (the threshold last).
   if( m_debrisEnabled )
   {
      sio.read( sizeof( m_debrisOutwardImpulse ), (void *) &m_debrisOutwardImpulse );
      sio.read( sizeof( m_debrisSpawnOffset ), (void *) &m_debrisSpawnOffset );
      sio.read( sizeof( m_debrisDuration ), (void *) &m_debrisDuration );
      sio.read( sizeof( m_debrisExplodeProbability ), (void *) &m_debrisExplodeProbability );
      sio.read( sizeof( m_debrisElasticity ), (void *) &m_debrisElasticity );
      sio.read( sizeof( m_debrisSinkDepth ), (void *) &m_debrisSinkDepth );
      sio.read( sizeof( m_debrisSettingsThreshold ), (void *) &m_debrisSettingsThreshold );
   }

   // Version >= 6 reads the blast damage; else 500.0f.
   if( version >= 6 )
      sio.read( &m_blastDamage );
   else
      m_blastDamage = 500.0f;

   if( slot0 )
   {
      sio.read( sizeof( m_pointA0 ), (void *) &m_pointA0 );
      sio.read( &m_floatsA[0] );
   }

   if( slot1 )
   {
      sio.read( &m_explosionEffectTags[1] );
      sio.read( sizeof( m_pointA1 ), (void *) &m_pointA1 );
      sio.read( &m_floatsA[1] );
   }
   else
      m_explosionEffectTags[1] = 0;

   if( slot2 )
   {
      sio.read( &m_explosionEffectTags[2] );
      sio.read( sizeof( m_pointA2 ), (void *) &m_pointA2 );
      sio.read( &m_floatsA[2] );
   }
   else
      m_explosionEffectTags[2] = 0;

   if( slot3 )
   {
      sio.read( &m_fireEffectTags[0] );
      sio.read( sizeof( m_fireOffset0 ), (void *) &m_fireOffset0 );
      sio.read( &m_fireDurations[0] );
   }
   else
      m_fireEffectTags[0] = 0;

   if( slot4 )
   {
      sio.read( &m_fireEffectTags[1] );
      sio.read( sizeof( m_fireOffset1 ), (void *) &m_fireOffset1 );
      sio.read( &m_fireDurations[1] );
      sio.read( &m_fireMessageDelays[0] );
   }
   else
      m_fireEffectTags[1] = 0;

   if( slot5 )
   {
      sio.read( &m_fireEffectTags[2] );
      sio.read( sizeof( m_fireOffset2 ), (void *) &m_fireOffset2 );
      sio.read( &m_fireDurations[2] );
      sio.read( &m_fireMessageDelays[1] );
   }
   else
      m_fireEffectTags[2] = 0;

   sio.read( &m_damageThreshold );
   sio.read( &m_burnDamage );

   // Version >= 7: the draw-shadow bool and four bytes of shadow interval.
   if( version >= 7 )
   {
      sio.read( &m_drawShadow );
      sio.read( &m_shadowMinUpdateInterval );
   }

   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}

// The mission-file mirror of read: the parent record, the version, the flags, the team mask, the
// class name, then each string-or-tag pair (a flag and the string while the string is set and
// its tag is zero, else a flag and the tag) and the remaining fields in read's order.
//@WRITTEN 0x00457da8 StaticShape::write
Persistent::Base::Error StaticShape::write( StreamIO &sio, int ver, int user )
{
   m_explosionTag = m_explosionEffectTags[0];

   if( Parent::write( sio, ver, user ) != Ok )
      return WriteError;

   sio.write( (Int32) StaticShape::version() );

   sio.write( m_v5FlagA );
   sio.write( m_v5FlagB );
   sio.write( teamMask );
   sio.writeCharString( m_structureScripts.className );

   sio.write( m_shapeCollFaces );
   sio.write( m_hulkCollFaces );
   sio.write( m_isShapeTransparent );
   sio.write( m_disableCollision );

   sio.write( m_replicatedValue );

   // The string goes out only while it is set and the tag word is zero (an integer test of the field).
   if( displayNameText != 0 && displayNameTag == 0 )
   {
      sio.write( true );
      Int32 len = (Int32) strlen( displayNameText );
      sio.write( len );
      sio.write( len, displayNameText );
   }
   else
   {
      sio.write( false );
      sio.write( displayNameTag );
   }

   if( preferredDisplayNameText != 0 && preferredDisplayNameTag == 0 )
   {
      sio.write( true );
      Int32 len = (Int32) strlen( preferredDisplayNameText );
      sio.write( len );
      sio.write( len, preferredDisplayNameText );
   }
   else
   {
      sio.write( false );
      sio.write( preferredDisplayNameTag );
   }

   // The bits byte, built from 0xc0.
   UInt8 bits = SaveFlagVersionTag | SaveFlagWriterMark;
   if( m_debrisEnabled )
      bits |= SaveFlagDebrisEnabled;
   if( m_hulkFrom )
      bits |= SaveFlagHulk67d;
   if( m_fireNoAnim )
      bits |= SaveFlagHulk67c;
   if( !( type & SSTargetableObjectType ) )
      bits |= SaveFlagTargetable;

   // The slot byte, OR'd in place.
   UInt8 slots = 0;
   if( m_explosionEffectTags[0] > 0 )
      slots |= SaveSlotExplosion0;
   if( m_explosionEffectTags[1] > 0 )
      slots |= SaveSlotExplosion1;
   if( m_explosionEffectTags[2] > 0 )
      slots |= SaveSlotExplosion2;
   if( m_fireEffectTags[0] > 0 )
      slots |= SaveSlotFire0;
   if( m_fireEffectTags[1] > 0 )
      slots |= SaveSlotFire1;
   if( m_fireEffectTags[2] > 0 )
      slots |= SaveSlotFire2;

   sio.write( bits );
   sio.write( slots );

   if( m_debrisEnabled )
   {
      sio.write( sizeof( m_debrisOutwardImpulse ), &m_debrisOutwardImpulse );
      sio.write( sizeof( m_debrisSpawnOffset ), &m_debrisSpawnOffset );
      sio.write( sizeof( m_debrisDuration ), &m_debrisDuration );
      sio.write( sizeof( m_debrisExplodeProbability ), &m_debrisExplodeProbability );
      sio.write( sizeof( m_debrisElasticity ), &m_debrisElasticity );
      sio.write( sizeof( m_debrisSinkDepth ), &m_debrisSinkDepth );
      sio.write( sizeof( m_debrisSettingsThreshold ), &m_debrisSettingsThreshold );
   }

   sio.write( m_blastDamage );

   if( m_explosionEffectTags[0] > 0 )
   {
      sio.write( sizeof( m_pointA0 ), &m_pointA0 );
      sio.write( m_floatsA[0] );
   }
   if( m_explosionEffectTags[1] > 0 )
   {
      sio.write( m_explosionEffectTags[1] );
      sio.write( sizeof( m_pointA1 ), &m_pointA1 );
      sio.write( m_floatsA[1] );
   }
   if( m_explosionEffectTags[2] > 0 )
   {
      sio.write( m_explosionEffectTags[2] );
      sio.write( sizeof( m_pointA2 ), &m_pointA2 );
      sio.write( m_floatsA[2] );
   }
   if( m_fireEffectTags[0] > 0 )
   {
      sio.write( m_fireEffectTags[0] );
      sio.write( sizeof( m_fireOffset0 ), &m_fireOffset0 );
      sio.write( m_fireDurations[0] );
   }
   if( m_fireEffectTags[1] > 0 )
   {
      sio.write( m_fireEffectTags[1] );
      sio.write( sizeof( m_fireOffset1 ), &m_fireOffset1 );
      sio.write( m_fireDurations[1] );
      sio.write( m_fireMessageDelays[0] );
   }
   if( m_fireEffectTags[2] > 0 )
   {
      sio.write( m_fireEffectTags[2] );
      sio.write( sizeof( m_fireOffset2 ), &m_fireOffset2 );
      sio.write( m_fireDurations[2] );
      sio.write( m_fireMessageDelays[1] );
   }

   sio.write( m_damageThreshold );
   sio.write( m_burnDamage );
   sio.write( m_drawShadow );
   sio.write( m_shadowMinUpdateInterval );

   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}

bool StaticShape::processArguments( int argc, const char **argv )
{
   if( argc >= 1 )
   {
      if( stricmp( argv[0], "true" ) == 0 )
      {
         type.set( SSTargetableObjectType );
         return Parent::processArguments( argc - 1, argv + 1 );
      }
      if( stricmp( argv[0], "false" ) == 0 )
      {
         type.clear( SSTargetableObjectType );
         return Parent::processArguments( argc - 1, argv + 1 );
      }
   }
   return Parent::processArguments( argc, argv );
}

// Returns the newest version `read` knows; write calls this directly.
//@WRITTEN 0x004583e8 StaticShape::version
int StaticShape::version()
{
   return sg_ssShapeObjectVersion;
}

//@WRITTEN 0x004583f0 StaticShape::setTeamMask
void StaticShape::setTeamMask( Int32 team )
{
   teamMask = team;
   setMaskBits( NetMaskTeam );
}

//@WRITTEN 0x00458404 StaticShape::updateShadowLighting
void StaticShape::updateShadowLighting()
{
   shadowRenderImage.shadowLightingScale = 1.0f;
   SimCollisionInfo collision;
   SimContainerQuery query;
   query.id = -1;
   query.type = -1;
   query.mask = SimTerrainObjectType | StaticInterior::ObjectType;
   Point3F center;
   m_mul( shapeInstance->getShape().fCenter, getTransform(), &center );
   query.box.fMin = center;
   query.box.fMin.z += shapeInstance->getShape().fRadius;
   query.box.fMax = center;
   query.box.fMax.z -= 100.0f;
   SimContainer *root = (SimContainer *) manager->findObject( SimRootContainerId );
   if( root->findLOS( query, &collision, SimCollisionImageQuery::Normal ) )
   {
      bool haveLight = false;
      UInt16 lightWord;
      if( collision.object->getType() & SimTerrainObjectType )
      {
         SimTerrain *terrain = (SimTerrain *) collision.object;
         if( terrain->getGridFile()->getMaterial( *(Point2F *) &collision.surfaces[ 0 ].position ) )
         {
            terrain->getGridFile()->getLighting( *(Point2F *) &collision.surfaces[ 0 ].position, lightWord );
            haveLight = true;
         }
      }
      else if( collision.object->getType() & StaticInterior::ObjectType )
         shadowRenderImage.shadowLightingScale = 1.0f;
      if( haveLight )
      {
         Point3F colour( (float)( ( 1.0L / 0xf00 ) * ( lightWord & 0xf00 ) ),
                         (float)( ( 1.0L / 0xf0 ) * ( lightWord & 0xf0 ) ),
                         (float)( ( 1.0L / 0xf ) * ( lightWord & 0xf ) ) );
         shadowRenderImage.shadowLightingScale = 0.299f * colour.x + 0.587f * colour.z + 0.114f * colour.y;
         shadowRenderImage.shadowLightingScale = shadowRenderImage.shadowLightingScale * 2.0f;
      }
   }
}

//@WRITTEN 0x004586b8 StaticShape::getDisplayNameTag
Int32 StaticShape::getDisplayNameTag() const
{
   if(!displayNameTag)
      return (getType().mask() & TurretTypeMask) ? IDSTR_TURRET : IDSTR_STRUCTURE;
   return displayNameTag;
}

// The default display name: the old text is freed, then a non-empty name that the tag dictionary already
// knows is kept as its tag and anything else as an owned copy of the text.  Mask 0x100 is the name's update bit.
//@WRITTEN 0x004586e8 StaticShape::setDisplayName
void StaticShape::setDisplayName( const char *text )
{
   delete [] displayNameText;
   displayNameText = 0;
   displayNameTag  = 0;
   if( text && strlen( text ) > 0 )
   {
      displayNameTag = SimTagDictionary::getDefine( manager, text );
      if( !displayNameTag )
      {
         displayNameText = new char[ strlen( text ) + 1 ];
         strcpy( displayNameText, text );
      }
   }
   setMaskBits( NetMaskDisplayNames );
}

//@WRITTEN 0x00458780 StaticShape::setPreferredDisplayName
void StaticShape::setPreferredDisplayName( const char *text )
{
   delete [] preferredDisplayNameText;
   preferredDisplayNameText = 0;
   preferredDisplayNameTag  = 0;
   if( text && strlen( text ) > 0 )
   {
      preferredDisplayNameTag = SimTagDictionary::getDefine( manager, text );
      if( !preferredDisplayNameTag )
      {
         preferredDisplayNameText = new char[ strlen( text ) + 1 ];
         strcpy( preferredDisplayNameText, text );
      }
   }
   setMaskBits( NetMaskDisplayNames );
}

