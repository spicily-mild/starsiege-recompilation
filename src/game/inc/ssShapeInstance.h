#ifndef _SS_SHAPE_INSTANCE_H_
#define _SS_SHAPE_INSTANCE_H_

// Typed layouts for the two original ES shape-instance classes used by vehicle and weapon loads.
// Their sizes and base constructors come from the descriptor and constructor.
#include <resManager.h>
#include <ts_shapeInst.h>
#include <m_mat3.h>
#include <ts_RenderContext.h>
#include <ts_camera.h>

class ESShapeInstance;
class ESPluginInstance;

class ESShapeInstance : public TSShapeInstance
{
public:
   enum { NoDetailLevel = -1 };   // lastAnimatedDetailLevel and savedDetailLevel when none is recorded

   TS::MaterialList skinMaterialList;
   TS::MaterialList uniformMaterialOverrideList;
   TS::MaterialList damageMaterialList;
   Vector<ESPluginInstance *> pluginChildren; // Vector ctor block size 5
   Int32             lastAnimatedDetailLevel;
   Int32             savedDetailLevel;
   Int32             collisionDetailLevel;
   char              skinTextureWildcard[ 8 ];   // four-byte prefix + "_*"

   ESShapeInstance( Resource<TSShape> const &shape, Resource<TS::MaterialList> const &mats, ResourceManager &rm );   // no caller in the image
   ESShapeInstance( Resource<TSShape> const &shape, ResourceManager &rm );
   // no declared destructor: the original one is compiler-generated (no vptr store);
   virtual void render( TS::RenderContext &rc );

   // Inline: the damage skin's entry `index` set to `mat` (ESDamage's and StaticShape's material overrides).
   void setDamageMaterial( int index, const TS::Material &mat )
   {
      damageMaterialList.setMaterial( index, mat );
   }

   void buildMaterialWildcard( const char *name );
   bool shapeHasTextureOverride() const;
   void shapeCopyWildcardTextureName( char *out ) const;
   void shapeCopyBaseWildcardTextureName( char *out ) const;
   bool loadSkinMaterials( const char *name, ResourceManager *rm );
   void selectSkinMaterialsRecursive();
   // The free recursive helper, exposed on the recovered ES layout so its material
   // pointers stay typed. With force=true it selects each node's damage list before descending.
   void resetDamageMaterialsRecursive( bool force );
   void rebuildMaterialListForShape( const TS::Material *source, ResourceManager *rm );

   void commitDetailLevelAndUpdate();
   // The index of the first sequence whose name matches `name` (case-insensitive,
   // sequences without a name skipped), or -1.  The Tank's tread-thread setup is its only caller.
   Int32 findSequenceIndexByName( const char *name );
   void attachPluginToNodes( char *nodeName, ESPluginInstance *plugin, const TMat3F &transform );
   void detachPluginFromNodes( char *nodeName, ESPluginInstance *plugin );
   // child-first, then set inherited ordinary detail scale; returns with ret 4.
   void setDetailScaleRecursive( float scale );
   // child-first projection-detail selection with the caller's bounds.
   Int32 selectDetailForProjectionRecursive( TS::RenderContext &rc, Int32 minDetail, Int32 maxDetail );
   void pushDetailLevelRecursive();
   void popDetailLevelRecursive();
   void setAlphaRecursive( bool enabled, float alpha );
   void updateChildDetailLevels( TS::RenderContext &rc, Int32 minDetail, Int32 maxDetail );
   // poses the node's first object at the sequence's cel key for `position` (the shell's preview).
   void findPreviewAnimationCelKey( Int32 nodeIndex, Int32 sequenceIndex, RealF position );
};

class ESPluginInstance : public ESShapeInstance
{
public:
   TMat3F pluginTransform;                        // flags + 3x3 rotation + translation

   // Inline: the original image has no out-of-line copy; the one construction site (inside
   // Weapon::initWeaponVisualsAndLight) expands the base call, vptr store and identity matrix.
   ESPluginInstance( Resource<TSShape> const &shape, ResourceManager &rm )
      : ESShapeInstance( shape, rm )
   {
      pluginTransform.identity();
   }
   // no declared destructor either

   // inline, laid out among weapon.cpp's instances (its first unit to emit the vtable).
   virtual void render( TS::RenderContext &rc )
   {
      rc.getCamera()->pushTransform( pluginTransform );
      ESShapeInstance::render( rc );
      rc.getCamera()->popTransform();
   }
};


#endif
