//
// simGuiBulletSimpleText.h -- SimGui::BulletSimpleText, the one-line label that draws a bullet bitmap beside its text.
// sizeof 0x2e4, base SimpleText.
// The debriefing builds one for each heading of its report (createAndAddTextLabel).
//
// Written (ssBulletSimpleText.cpp): constructor, destructor, onAdd (loads the bullet, tag 0x2718d,
// marks it transparent and widens the label by its width + 5), onRender and resize.
//
#ifndef _SS_BULLET_SIMPLE_TEXT_H_
#define _SS_BULLET_SIMPLE_TEXT_H_

#include "simGuiSimpleText.h"
#include "simResource.h"
#include "g_bitmap.h"

namespace SimGui
{

class BulletSimpleText : public SimpleText
{
   typedef SimpleText Parent;
   Resource<GFXBitmap> hBullet;
public:
   DECLARE_PERSISTENT( BulletSimpleText );           // tag 'SGBs'
   BulletSimpleText();
   ~BulletSimpleText();
   bool onAdd();
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
};

}

#endif
