#ifndef _SSVEHICLECOLLISIONIMAGE_H_
#define _SSVEHICLECOLLISIONIMAGE_H_

//
// vehicleCollision.h -- the Vehicle's collision image, split out of ssVehicleParts.h so
// ssVehicleClass.h can embed it BY value (ssVehicleParts.h includes ssVehicleClass.h, so the
// complete type could not be reached from the Vehicle class without this header).
//
#include <simCollision.h>
#include <m_point.h>


//---------------------------------------------------------------------------------------------
// The Vehicle's collision image.
//
// SimCollisionImage is THIS TREE'S class (inc/simCollision.h) and it is the right base: the original
// base constructor writes exactly a vtable and two bytes,
// which is `moveable` and `trigger` in declaration order, and the next constructor adds 0x10 to
// reach the transform.  The tree's declaration gives sizeof(SimCollisionImage) == 0x44:
//
//      vptr
//      int   type
//      int   priority
//      bool  moveable
//      bool  trigger
//      TMat3F transform      RMat3F(Int32 flags + float m[3][3] = 0x28) + Point3F p = 0x34
//
// and the original derived constructor's first own field follows the base.  Those two agree without
// sharing a basis, which is why the class is reused rather than re-declared by offset.
//
// The derived fields are recovered from the class's own collide, its destructor
// and the routine that fills it, createCollisionImages -- see
// ssCreateCollisionImages and VehicleCollisionImage::collide in ssVehicleParts.cpp. The class is the
// original composite vehicle image: a shape image (the "coll0" detail of the vehicle's shape) and one
// or two sphere images, chosen per colliding image type. Vehicle::processQuery's 0x407 arm
// hands THIS object, embedded in the vehicle, to every collision query.
namespace TS { class ShapeInstance; }
class SimCollisionTS3Image;
typedef TS::ShapeInstance TSShapeInstance;

class VehicleCollisionImage : public SimCollisionImage
{
public:
   // initialised to 2.  Vehicle::processQuery's 0x407 arm overwrites it with the query's
   // context dword (collisionImage.queryContext = the query's detail), so it holds the context of the
   // LAST collision-image query: 3 from a projectile's sweep, 2 from the spawn-site
   // obstruction check.  collide() tests it against 3.
   Int32 queryContext;

   SimCollisionTS3Image *shapeImage;   // operator new( 0x68 ) in createCollisionImages
   SimCollisionSphereImage *sphereImage;   // operator new( 0x54 )
   SimCollisionSphereImage *extraSphereImage;     // a second sphere image, built only
                               //        (not the herc's path); null for a herc

   // The two spheres collide() loads into sphereImage.  A LINE image (type 3) is tested against the
   // "line" sphere, every other image type against the "other" sphere.
   Point3F otherCentre;        // copied to the sphere image when type != Line
   Point3F lineCentre;         // copied to the sphere image when type == Line
   float otherRadius;          // copied to the sphere image when type != Line
   float lineRadius;           // copied to the sphere image when type == Line

   // Initialised to 0 (a byte).  With queryContext != 3 it still selects the shape image.
   // Who sets it is not known.
   UInt8 shapeAlways;

   VehicleCollisionImage();
   ~VehicleCollisionImage();

   // Slot 1, read whole.  See ssVehicleParts.cpp.
   bool collide( SimCollisionImage *, CollisionSurfaceList * );

   // createCollisionImages, the vehicle's image builder: takes this (the
   // vehicle's collision image, the shape instance and isServer in registers ), the callee pops 0x10 -- a by-value Point3F and
   // the float radius.  A herc passes the definition's two Point3F members
   // (initHercCollisionAndPhysics; hercColl's four arguments).  `isServer` is
   // `getManager( server ) == vehicle->manager`.  The sphere and shape images are heap objects owned
   // by this image and deleted by its destructor.
   void createCollisionImages( TSShapeInstance *inst, bool isServer, Point3F centre, float radius );

   // nothing in the image refers to it: createCollisionImages with the same arguments, then
   // both spheres at the given centre and radius, the extra sphere a radius above it in y and
   // the ordinary one a radius below.
   void createStackedCollisionImages( TSShapeInstance *inst, bool isServer, Point3F centre, float radius );
};


#endif
