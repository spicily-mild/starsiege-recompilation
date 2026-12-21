#ifndef _SSBEAMRENDERIMAGE_H_
#define _SSBEAMRENDERIMAGE_H_
// Real ESBeam render image: RTTI gives size0xc8 and a TS::Material member.
// Constructor 0x48cb20, destructor 0x48caf4, virtual render 0x4893fc.
#include <simRenderGrp.h>
#include <ts_material.h>

class ESBeamRenderImage : public SimRenderImage
{
public:
   Point3F segmentOrigin;
   Point3F segmentDirection;
   float startDistance;
   UInt8 nearEdgeBuilt;
   UInt8 farEdgeBuilt;
   UInt8 spacerAfterEdges[2];
   Point3F nearEdge;
   Point3F farEdge;
   float tailFraction;
   float headFraction;
   Point3F tailPoint;
   Point3F headPoint;
   Int32 fillColor;
   UInt8 textured;
   UInt8 spacerAfterTextured[3];
   TS::Material material;
   float opacity;
   UInt8 translucent;
   UInt8 drawnTranslucent;
   UInt8 spacerEnd[2];

   ESBeamRenderImage()
      : SimRenderImage(), material()
   {
   }
   // No declared destructor: the original is the implicit one (destroys the Material member, no vtable store).
   void render(TS::RenderContext &);
   void setSortValue(TS::Camera *);
};


#endif
