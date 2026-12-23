#ifndef _SS_FOOTPRINTS_H_
#define _SS_FOOTPRINTS_H_
#include <simContainer.h>
#include <simRenderGrp.h>
#include <g_bitmap.h>
#include <resManager.h>

class Footprints : public SimContainer
{
   typedef SimContainer Parent;
public:
   class Image : public SimRenderImage {
   public:
      Footprints *owner;
      Image( Footprints *p ) : owner( p ) {}
      void render( TS::RenderContext &rc );
   };
   friend class Image;
   Image *image;
   Int32 bitmapTag;
   Resource<GFXBitmap> bitmap;
   float radius;
   float halfWidth;
   float scaledHeight;
   Vector<Point3F> points0;
   Vector<Point3F> points1;
   Vector<Point3F> points2;
   Vector<Point3F> points3;
   Vector<Box3F> boxes;
   Int32 tail;
   Int32 head;
   void advanceTail( Int32 n );
   void updateBounds();
   void renderFootprints( TS::RenderContext &rc );
public:
   Footprints( Int32 tag, float width, float height );
   ~Footprints();
   bool onAdd();
   void updateContainer();
   bool processQuery( SimQuery *query );
   void addFootprint( Point3F &point, const Point3F &normal, const TMat3F &transform );
};
#endif
