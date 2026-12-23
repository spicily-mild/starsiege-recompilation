#ifndef _SSVEHICLERENDERIMAGE_H_
#define _SSVEHICLERENDERIMAGE_H_

//=================================================================================================
//
//    RTTI sizeof 0x2e4, base ShadowRenderImage (sizeof 0x224, ) : BaseShadowRenderImage
//    vtable
//    constructor (140 B, called with the object in a register, no arguments), `new 0x2e4` by
//                      Tank::onAdd; Herc's and Flyer's onAdd build the same object
//
// The class's render and shadow overrides are at the original.
//=================================================================================================

#include <ts_shapeInst.h>
#include <shadowRenderImage.h>
#include <ts_material.h>
#include <tVector.h>

class ESShapeInstance;
class ResourceManager;

class VehicleRenderImage : public ShadowRenderImage
{
  public:
   bool         animationDetailEnabled;
   float        shapeDetailScale;
   float        shadowRenderFactor;
   float        brightness;           // smoothed ground-light level
   ESShapeInstance *shapeInstance;    // the vehicle's loaded ES shape instance
   bool         groundMaterialEnabled; // selects the collision-light path. A signed char and a BYTE: setEffectFlagAndPlay (ssSensorNet.cpp) stores the cloak request into it unconverted
   bool         materialOverrideActive; // current override state
   TS::Material currentMaterial;      // copied by setMaterialIfChanged
   ColorF       surfaceLight;         // red/green/blue = packed lighting high/middle/low nibbles
   ResourceManager *resourceManager;  // object-2 manager's ResourceManager
   Box3F        collisionBounds;
   Point3F      collisionCenter;
   float        collisionRadius;
   // Both lists are indexed by the current detail level; each value is passed to
   // findPreviewAnimationCelKey as a ShapeInstance node index. The second is applied after the
   // first.
   Vector<int>  animationNodeIndicesByDetail;
   Vector<int>  additionalAnimationNodeIndicesByDetail; // Vector<int>( 5 )
   // Read by GuiVehicleView::setPreviewObject and passed to findSubSequence as a sequence index.
   // Nothing writes it here; the constructor leaves it untouched.
   Int32        previewAnimationSequenceIndex;

   VehicleRenderImage();
   virtual void render( TS::RenderContext &rc );
   virtual void getUnknownPolys( SimContainer *container );
   virtual void setShadowDetailsA( TS::RenderContext &rc );

   void setAnimationDetail( bool enabled, Int32 detail );
   void clearMaterialOverrideActive();
   void resetMaterialList();
   bool setMaterialIfChanged( const TS::Material *source, bool compareNames );
   void updateGroundMaterial();
};


#endif
