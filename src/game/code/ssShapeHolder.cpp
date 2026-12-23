//
// ssShapeHolder.cpp -- the Herc's shape holder: the resource handle and the shape instance.
//
// See inc/ssShapeHolder.h for the typed original ES instance layouts built by loadHercShape
// and for the remaining plugin-attachment limits.
//
#include <string.h>
#include <stdio.h>
#include <filstrm.h>
#include <ctype.h>
#include <g_bitmap.h>
#include <resManager.h>
#include <ts_shape.h>
#include <ts_shapeInst.h>
#include <ts_RenderContext.h>
#include <ts_camera.h>

#include <ssShapeHolder.h>
#include <ssShapeInstance.h>
#include <ssDamageMaterials.h>
#include <damage.h>
#include <gfxRes.h>                  // stable build: ResourceTypeGFXBitmap
#include <console.h>
#line 22


//---------------------------------------------------------------------------------------------
// Constructor: the same body over the shape instance's material-list constructor (nothing in the image calls it).
//@WRITTEN 0x004bdefc ESShapeInstance::ESShapeInstance
ESShapeInstance::ESShapeInstance(
   Resource<TSShape> const &shape, Resource<TS::MaterialList> const &mats, ResourceManager &rm )
   : TSShapeInstance( shape, mats, rm ), pluginChildren( 5 )
{
   skinMaterialList = getMaterialList();
   damageMaterialList = getMaterialList();
   skinTextureWildcard[ 0 ] = 0;
   skinMaterialList.load( rm, 1 );
   damageMaterialList.load( rm, 1 );
   collisionDetailLevel = fpShape->findDetail( "coll0" );
   lastAnimatedDetailLevel = NoDetailLevel;
   savedDetailLevel = NoDetailLevel;
}

//---------------------------------------------------------------------------------------------
// Constructor is the common ESShapeInstance base for both vehicle and weapon shapes.
// The weapon's derived TMat3F is not present on a vehicle's 0x1bc-byte instance.
//@WRITTEN 0x004bdfb8 ESShapeInstance::ESShapeInstance
ESShapeInstance::ESShapeInstance(
   Resource<TSShape> const &shape, ResourceManager &rm )
   : TSShapeInstance( shape, rm ), pluginChildren( 5 )
{
   skinMaterialList = getMaterialList();
   damageMaterialList = getMaterialList();
   skinTextureWildcard[ 0 ] = 0;
   skinMaterialList.load( rm, 1 );
   damageMaterialList.load( rm, 1 );
   collisionDetailLevel = fpShape->findDetail( "coll0" );
   lastAnimatedDetailLevel = NoDetailLevel;
   savedDetailLevel = NoDetailLevel;
}

//@WRITTEN 0x004be064 ESShapeInstance::findSequenceIndexByName
Int32 ESShapeInstance::findSequenceIndexByName( const char *name )
{
   const Vector<TS::Shape::Sequence> &sequences = fpShape->fSequences;
   for( Int32 i = 0; i < sequences.size(); i++ )
   {
      if( sequences[ i ].fName != -1
          && stricmp( fpShape->fNames[ sequences[ i ].fName ], name ) == 0 )
         return i;
   }
   return -1;
}

//@WRITTEN 0x004be0c0 ESShapeInstance::pushDetailLevelRecursive
void ESShapeInstance::pushDetailLevelRecursive()
{
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->pushDetailLevelRecursive();       // recursive child walk

   if( collisionDetailLevel != -1 )
   {
      savedDetailLevel = getDetailLevel();
      setDetailLevel( collisionDetailLevel );
   }
}

//@WRITTEN 0x004be104 ESShapeInstance::popDetailLevelRecursive
void ESShapeInstance::popDetailLevelRecursive()
{
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->popDetailLevelRecursive();        // recursive child walk

   if( savedDetailLevel != NoDetailLevel )
   {
      setDetailLevel( savedDetailLevel );
      savedDetailLevel = NoDetailLevel;
   }
}

//@WRITTEN 0x004be148 ESShapeInstance::commitDetailLevelAndUpdate
void ESShapeInstance::commitDetailLevelAndUpdate()
{
   lastAnimatedDetailLevel = getDetailLevel();
   animate();                                                   // ensure transforms current
}

//@WRITTEN 0x004be158 ESShapeInstance::render
void ESShapeInstance::render( TS::RenderContext &rc )
{
   if( getDetailLevel() != lastAnimatedDetailLevel )
      commitDetailLevelAndUpdate();

   TSShapeInstance::render( rc );
}

//@WRITTEN 0x004be17c ESShapeInstance::rebuildMaterialListForShape
void ESShapeInstance::rebuildMaterialListForShape( const TS::Material *source,
                                                    ResourceManager *rm )
{
   Int32 i;
   if( uniformMaterialOverrideList.isLoaded() )
      uniformMaterialOverrideList.unload();

   if( !source )
      fpMaterialList = &skinMaterialList;
   else
   {
      const Int32 materialCount = skinMaterialList.getMaterialsCount();
      uniformMaterialOverrideList.setSize( materialCount, 1 );
      uniformMaterialOverrideList.setDetailLevel( 0 );
      for( i = 0; i < materialCount; ++i )
         uniformMaterialOverrideList.setMaterial( i, *source );
      uniformMaterialOverrideList.load( *rm, true );
      fpMaterialList = &uniformMaterialOverrideList;
   }

   for( i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->rebuildMaterialListForShape( source, rm );
}

// compares the pattern verbatim to lowercased text, including signed chars.
//@WRITTEN 0x004be26c matchWildcardCaseInsensitive
static bool shapeMaterialWildcardMatches( const char *pattern, const char *text )
{
   switch( *pattern )
   {
      case 0:
         return *text == 0;
      case '*':
         return shapeMaterialWildcardMatches( pattern + 1, text ) ||
                ( *text && shapeMaterialWildcardMatches( pattern, text + 1 ) );
      case '?':
         return *text && shapeMaterialWildcardMatches( pattern + 1, text + 1 );
      default:
         return tolower( (int) *text ) == (int) *pattern &&
                shapeMaterialWildcardMatches( pattern + 1, text + 1 );
   }
}

// The skin wildcard keeps the first four characters of the skin name ("name_*").  An enum, because a const
// local would change the original's compare of the name's first character into a load and test.
enum { SS_SKIN_PREFIX_LENGTH = 4 };

//@WRITTEN 0x004be30c ESShapeInstance::buildMaterialWildcard
void ESShapeInstance::buildMaterialWildcard( const char *name )
{
   if( name && *name )
   {
      strncpy( skinTextureWildcard, name, SS_SKIN_PREFIX_LENGTH );
      skinTextureWildcard[ SS_SKIN_PREFIX_LENGTH ] = 0;
      strcat( skinTextureWildcard, "_*" );
      strlwr( skinTextureWildcard );
   }
   else
      skinTextureWildcard[ 0 ] = 0;
}

// stable build: the name comes from other players.  A shape (.dts) or another file that is no picture was put into the
// material as one, which made the vehicle invisible.  One console line per name, for the first 32 names.
static bool skinIsPicture( const char *name, ResourceManager *rm )
{
   ResourceObject *file = rm->find( name );
   if( file && dynamic_cast<ResourceTypeGFXBitmap *>( file->type ) )
   {
      Resource<GFXBitmap> bitmap( rm->load( name, true ) );
      if( bitmap.operator bool() )
         return true;
   }
   static char told[ 32 ][ TS::Material::MapFilenameMaxV2 ];
   static Int32 toldCount = 0;
   Int32 i;
   for( i = 0; i < toldCount && stricmp( told[ i ], name ); i++ )
      ;
   if( i == toldCount && toldCount < 32 )
   {
      strcpy( told[ toldCount++ ], name );
      Console->printf( "Skin \"%s\" is not a picture, the stock skin is shown", name );
   }
   return false;
}

#line 176
//@WRITTEN 0x004be354 ESShapeInstance::loadSkinMaterials
bool ESShapeInstance::loadSkinMaterials( const char *name, ResourceManager *rm )
{
   if( !skinTextureWildcard[ 0 ] || !name || !*name )
   {
      skinMaterialList.unload();
      skinMaterialList = *fpShape->getMaterialList();
      skinMaterialList.load( *rm, true );
      return true;
   }
   if( strlen( name ) >= TS::Material::MapFilenameMaxV2 )
      return false;

   TS::MaterialList originalMaterials( *fpShape->getMaterialList() );
   UInt8 found = 0;
   const Int32 count = skinMaterialList.getMaterialsCount();
   Int32 i;
   for( i = 0; i < count && found != 1; ++i )
   {
      const TS::Material &material = originalMaterials.getMaterial( i );
      if( ( material.fParams.fFlags & TS::Material::MatFlags ) == TS::Material::MatTexture &&
          shapeMaterialWildcardMatches( skinTextureWildcard, material.fParams.fMapFile ) )
         found = true;
   }
   if( !found )
      return false;
   if( !rm->findFile( name ) )
      return false;
   if( !skinIsPicture( name, rm ) )                      // stable build
   {
      loadSkinMaterials( 0, rm );
      return false;
   }
#line 204

   skinMaterialList.unload();
   for( i = 0; i < count; ++i )
   {
      const TS::Material &material = originalMaterials.getMaterial( i );
      if( ( material.fParams.fFlags & TS::Material::MatFlags ) == TS::Material::MatTexture &&
          shapeMaterialWildcardMatches( skinTextureWildcard, material.fParams.fMapFile ) )
      {
         TS::Material &skin = skinMaterialList.getMaterial( i );
         strcpy( skin.fParams.fMapFile, name );
      }
   }
   // owns a Resource handle. Its bool conversion checks both the
   // handle and payload; its destructor unlocks the handle after saving true.
   Resource<GFXBitmap> bitmap( rm->load( name, true ) );
   if( bitmap.operator bool() && bitmap->paletteIndex == (DWORD) -1 )
   {
      const DWORD skinPaletteIndex = 8;
      bitmap->paletteIndex = skinPaletteIndex;
   }
   skinMaterialList.load( *rm, true );
   return true;
}

// copies the last active texture name matched by the wildcard.
//@WRITTEN 0x004be598 ESShapeInstance::shapeCopyWildcardTextureName
void ESShapeInstance::shapeCopyWildcardTextureName( char *out ) const
{
   const Int32 count = skinMaterialList.getMaterialsCount();
   TS::MaterialList base( *getShape().getMaterialList() );
   out[ 0 ] = 0;
   for( Int32 i = 0; i < count && skinTextureWildcard[ 0 ] != 0; i++ )
   {
      const TS::Material &baseMaterial = base.getMaterial( i );
      if( ( baseMaterial.fParams.fFlags & TS::Material::MatFlags ) == TS::Material::MatTexture &&
          shapeMaterialWildcardMatches( skinTextureWildcard, baseMaterial.fParams.fMapFile ) )
      {
         const TS::Material &activeMaterial = skinMaterialList.getMaterial( i );
         strcpy( out, activeMaterial.fParams.fMapFile );
      }
   }
}

// is the same walk over the shape's BASE list alone (the count and the name both come from the copy): the last base texture
// name the wildcard matches.
//@WRITTEN 0x004be670 ESShapeInstance::shapeCopyBaseWildcardTextureName
void ESShapeInstance::shapeCopyBaseWildcardTextureName( char *out ) const
{
   TS::MaterialList base( *getShape().getMaterialList() );
   out[ 0 ] = 0;
   const Int32 count = base.getMaterialsCount();
   for( Int32 i = 0; i < count && skinTextureWildcard[ 0 ] != 0; i++ )
   {
      const TS::Material &baseMaterial = base.getMaterial( i );
      if( ( baseMaterial.fParams.fFlags & TS::Material::MatFlags ) == TS::Material::MatTexture )
         if( shapeMaterialWildcardMatches( skinTextureWildcard, baseMaterial.fParams.fMapFile ) )
            strcpy( out, baseMaterial.fParams.fMapFile );
   }
}

// checks the active list against the shape's base list at the same index.
//@WRITTEN 0x004be720 ESShapeInstance::shapeHasTextureOverride
bool ESShapeInstance::shapeHasTextureOverride() const
{
   const Int32 count = skinMaterialList.getMaterialsCount();
   for( Int32 i = 0; i < count; i++ )
   {
      const TS::Material &material = skinMaterialList.getMaterial( i );
      if( ( material.fParams.fFlags & TS::Material::MatFlags ) == TS::Material::MatTexture )
      {
         const TS::MaterialList *base = getShape().getMaterialList();
         const TS::Material &baseMaterial = base->getMaterial( i );
         if( stricmp( material.fParams.fMapFile, baseMaterial.fParams.fMapFile ) != 0 )
            return true;
      }
   }
   return false;
}

// is a free recursive helper in the original image. Its complete layout is the ES
// instance: it points at the active material list, the next is the uniform override list, and
// the third is the damage list. The renderer calls it with force=true, then restores skin/override
// lists through selectSkinMaterialsRecursive after drawing.
//@ 0x004be7a8
void ESShapeInstance::resetDamageMaterialsRecursive( bool force )
{
   if( !force && fpMaterialList == &uniformMaterialOverrideList )
      return;
   fpMaterialList = &damageMaterialList;
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->resetDamageMaterialsRecursive( true );
}

//@WRITTEN 0x004be7e8 ESShapeInstance::selectSkinMaterialsRecursive
void ESShapeInstance::selectSkinMaterialsRecursive()
{
   // writes the active pointer only. The older engine
   // setMaterialList accessor also releases frMaterialList; the original path does not.
   if( uniformMaterialOverrideList.isLoaded() )
      fpMaterialList = &uniformMaterialOverrideList;
   else
      fpMaterialList = &skinMaterialList;
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->selectSkinMaterialsRecursive();
}


//@WRITTEN 0x004be82c ESShapeInstance::setAlphaRecursive
void ESShapeInstance::setAlphaRecursive( bool enabled, float alpha )
{
   for( int i = 0; i < pluginChildren.size(); i++ )
      pluginChildren[ i ]->setAlphaRecursive( enabled, alpha );
   setAlphaAlways( enabled, alpha );
}

//@WRITTEN 0x004be87c ESShapeInstance::attachPluginToNodes
void ESShapeInstance::attachPluginToNodes( char *nodeName, ESPluginInstance *plugin,
                                           const TMat3F &transform )
{
   int node;
   pluginChildren.push_back( plugin );
   char *last = strlen( nodeName ) - 1 + nodeName;
   if( *last != '0' )
      AddPluginObject( nodeName, plugin, transform );
   else {
      while( *last <= '9' && ( node = getShape().findNode( nodeName ) ) != -1 ) {
         fNodeInstanceList[ node ]->AddPluginObject( plugin, transform );
         ++*last;
      }
      *last = 0;
      if( ( node = getShape().findNode( nodeName ) ) != -1 )
         fNodeInstanceList[ node ]->AddPluginObject( plugin, transform );
      *last = '0';
   }
}

//@WRITTEN 0x004be948 ESShapeInstance::detachPluginFromNodes
void ESShapeInstance::detachPluginFromNodes( char *nodeName, ESPluginInstance *plugin )
{
   int node;
   if( pluginChildren.size() ) {
      int index = 0;
      while( index < pluginChildren.size() ) {
         if( pluginChildren[ index ] == plugin )
            break;
         ++index;
      }
      pluginChildren.erase( index );
      char *last = strlen( nodeName ) - 1 + nodeName;
      if( *last != '0' )
         RemovePluginObject( nodeName, plugin );
      else {
         while( *last <= '9' && ( node = getShape().findNode( nodeName ) ) != -1 ) {
            fNodeInstanceList[ node ]->RemovePluginObject( plugin );
            ++*last;
         }
         *last = 0;
         if( ( node = getShape().findNode( nodeName ) ) != -1 )
            fNodeInstanceList[ node ]->RemovePluginObject( plugin );
         *last = '0';
      }
   }
}

//@WRITTEN 0x004bea3c ESShapeInstance::setDetailScaleRecursive
void ESShapeInstance::setDetailScaleRecursive( float scale )
{
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->setDetailScaleRecursive( scale ); // child-first recursion
   setDetailScale( scale );
}

//@WRITTEN 0x004bea74 ESShapeInstance::selectDetailForProjectionRecursive
Int32 ESShapeInstance::selectDetailForProjectionRecursive( TS::RenderContext &rc,
                                                           Int32 minDetail,
                                                           Int32 maxDetail )
{
   for( Int32 i = 0; i < pluginChildren.size(); ++i )
      pluginChildren[ i ]->selectDetailForProjectionRecursive( rc, minDetail, maxDetail );
   return selectDetail( rc, minDetail, maxDetail );
}

//@WRITTEN 0x004beac0 ESShapeInstance::updateChildDetailLevels
void ESShapeInstance::updateChildDetailLevels( TS::RenderContext &rc, Int32 minDetail, Int32 maxDetail )
{
   for( int i = 0; i < pluginChildren.size(); i++ )
   {
      pluginChildren[ i ]->selectDetailForProjectionRecursive( rc, minDetail, maxDetail );
      pluginChildren[ i ]->commitDetailLevelAndUpdate();
   }
}

//---------------------------------------------------------------------------------------------
// The shape dump the shell's preview uses: one line per node of a detail level's tree, indented
// five spaces a level, then the whole shape as a text file.  (Their callers are not in the tree;
// the module's string pool has "%s%s", "Shape File: %s", "Hierarchy:", "Sequences:" and "(none)".)
//---------------------------------------------------------------------------------------------

// A member: the node list is read directly (`fNodeInstanceList[ nodeIndex ]`, the address formed and then read), not
// through getNode, which only a member of a ShapeInstance subclass can do.
//@WRITTEN 0x004beb0c findPreviewAnimationCelKey
void ESShapeInstance::findPreviewAnimationCelKey( Int32 nodeIndex, Int32 sequenceIndex, RealF position )
{
   TS::ShapeInstance::NodeInstance *node = fNodeInstanceList[ nodeIndex ];
   if( node->fObjectList.empty() )
      return;

   TS::ShapeInstance::ShapeObjectInstance *object =
      dynamic_cast<TS::ShapeInstance::ShapeObjectInstance *>( node->fObjectList[ 0 ] );
   if( !object )
      return;

   TS::Shape::SubSequence const *subSequence =
      object->fObject.findSubSequence( getShape(), sequenceIndex );
   if( !subSequence )
      return;

   TS::Shape::Keyframe const *key =
      &subSequence->findCelKey( getShape(), position );
   object->fFrameIndex = 0;
   object->fMatIndex = 0;
   object->fVisible = true;
   if( key->usesFrameTrack() )
      object->fFrameIndex = key->getIndex();
   if( key->usesVisibilityTrack() )
      object->fVisible = key->getVisibility() != 0;
   if( key->usesMaterialTrack() )
      object->fMatIndex = key->getMatIndex();
}

// the node, then its first child one level in, then its next sibling at this level.
//@ 0x004bebd0
static void writeShapeNodeLine( Int32 depth, FileWStream &stream, TS::ShapeInstance::NodeInstance *node, TS::Shape const &shape )
{
   if( node )
   {
      char indent[ 256 ];
      for( Int32 i = 0; i < depth * 5; i++ )
         indent[ i ] = ' ';
      indent[ depth * 5 ] = 0;

      const char *name = "";
      if( node->fNode.fName != -1 )
         name = shape.fNames[ node->fNode.fName ];

      char line[ 512 ];
      sprintf( line, "%s%s\r\n", indent, name );
      stream.write( strlen( line ), line );

      writeShapeNodeLine( depth + 1, stream, node->fpChild, shape );
      writeShapeNodeLine( depth, stream, node->fpNext, shape );
   }
}

//@ 0x004becac
void dumpShapeToFile( TS::ShapeInstance *shapeInstance, const char *fileName )
{
   FileWStream stream( fileName, true );
   TS::Shape const &shape = shapeInstance->getShape();
   char line[ 256 ];
   Int32 i;

   sprintf( line, "Shape File: %s\r\n\r\n", fileName );
   stream.write( strlen( line ), line );

   sprintf( line, "Hierarchy:\r\n" );
   stream.write( strlen( line ), line );
   for( i = 0; i < shape.fDetails.size(); i++ )
   {
      TS::ShapeInstance::NodeInstance *detail = shapeInstance->getDetail( i );
      const char *name = "";
      if( detail->fNode.fName != -1 )
         name = shape.fNames[ detail->fNode.fName ];
      sprintf( line, "%s (detail level %d)\r\n", name, i );
      stream.write( strlen( line ), line );
      writeShapeNodeLine( 1, stream, detail->fpChild, shape );
   }

   sprintf( line, "\r\nSequences:\r\n" );
   stream.write( strlen( line ), line );
   for( i = 0; i < shape.fSequences.size(); i++ )
   {
      const char *name = "(none)";
      if( shape.fSequences[ i ].fName != -1 )
         name = shape.fNames[ shape.fSequences[ i ].fName ];
      sprintf( line, "%3d: %s\r\n", i, name );
      stream.write( strlen( line ), line );
   }
}
