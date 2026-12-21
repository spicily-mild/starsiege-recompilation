#include <simTagDictionary.h>
#include <g_surfac.h>
#include "ssTags.h"
#include "simGuiCanvas.h"
#include "simGame.h"

namespace SimGui
{
void drawDashedHorizontalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color);
void drawDashedVerticalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color);

// a border with a dot at each corner -- the four edges inset two pixels from the
// corners, and a point one pixel in from each corner.
//@WRITTEN 0x004c0e88 drawBeveledRectBorder
void drawBeveledRectBorder(GFXSurface *sfc, const RectI *r, DWORD color)
{
   Point2I a, b;
   a.x = r->upperL.x + 2;
   b.x = r->lowerR.x - 2;
   a.y = b.y = r->upperL.y;
   sfc->drawLine2d(&a, &b, color);
   a.y = b.y = r->lowerR.y;
   sfc->drawLine2d(&a, &b, color);
   a.y = r->upperL.y + 2;
   b.y = r->lowerR.y - 2;
   a.x = b.x = r->upperL.x;
   sfc->drawLine2d(&a, &b, color);
   a.x = b.x = r->lowerR.x;
   sfc->drawLine2d(&a, &b, color);

   a.x = r->upperL.x + 1;
   a.y = r->upperL.y + 1;
   sfc->drawPoint2d(&a, color);
   a.x = r->lowerR.x - 1;
   sfc->drawPoint2d(&a, color);
   a.x = r->upperL.x + 1;
   a.y = r->lowerR.y - 1;
   sfc->drawPoint2d(&a, color);
   a.x = r->lowerR.x - 1;
   sfc->drawPoint2d(&a, color);
}
}

// Surface and color in registers, RectI by value on the stack.
//@WRITTEN 0x004c0fac drawHudPanelBackground
void drawHudPanelBackground( GFXSurface *s, Int32 color, RectI rect )
{
   Point2I a( rect.upperL.x + 1, rect.upperL.y );
   Point2I b( rect.lowerR.x - 1, rect.upperL.y );
   s->drawLine2d( &a, &b, color );
   a.y = b.y = rect.lowerR.y;
   s->drawLine2d( &a, &b, color );
   ++rect.upperL.y;
   --rect.lowerR.y;
   s->drawRect2d_f( &rect, color );
}

namespace SimGui
{
// a frame with clipped corners -- four edges inset two pixels from each corner, and
// three pixels rounding every corner.  GuiBmpList::drawCell draws each cell's twice.
//@WRITTEN 0x004c1024 drawRoundedFrame
void drawRoundedFrame(GFXSurface *sfc, const RectI *r, DWORD color)
{
   Point2I a(r->upperL.x + 2, r->upperL.y);
   Point2I b(r->lowerR.x - 2, r->upperL.y);
   sfc->drawLine2d(&a, &b, color);
   a.y = r->lowerR.y;
   b.y = r->lowerR.y;
   sfc->drawLine2d(&a, &b, color);
   a.set( r->upperL.x, r->upperL.y + 2 );
   b.set( r->upperL.x, r->lowerR.y - 2 );
   sfc->drawLine2d(&a, &b, color);
   a.x = r->lowerR.x;
   b.x = r->lowerR.x;
   sfc->drawLine2d(&a, &b, color);

   a = r->upperL;
   a.x++;
   a.y++;
   sfc->drawPoint2d(&a, color);
   a.x++;
   sfc->drawPoint2d(&a, color);
   a.x--;
   a.y++;
   sfc->drawPoint2d(&a, color);

   Int32 left = r->upperL.x + 1;
   a.set( left, r->lowerR.y - 1 );
   sfc->drawPoint2d(&a, color);
   a.x++;
   sfc->drawPoint2d(&a, color);
   a.x--;
   a.y--;
   sfc->drawPoint2d(&a, color);

   a.set( r->lowerR.x - 1, r->upperL.y + 1 );
   sfc->drawPoint2d(&a, color);
   a.x--;
   sfc->drawPoint2d(&a, color);
   a.x++;
   a.y++;
   sfc->drawPoint2d(&a, color);

   a = r->lowerR;
   a.x--;
   a.y--;
   sfc->drawPoint2d(&a, color);
   a.x--;
   sfc->drawPoint2d(&a, color);
   a.x++;
   a.y--;
   sfc->drawPoint2d(&a, color);
}

// a frame of dashes -- the top and bottom edges as dashed runs, the left and right
// edges likewise (the horizontal ones start two pixels in, the vertical ones one pixel in).
//@WRITTEN 0x004c122c drawDashedFrame
void drawDashedFrame(GFXSurface *sfc, const RectI *r, DWORD color)
{
   Point2I a, b;
   a.x = r->upperL.x + 2;
   b.x = r->lowerR.x - 1;
   a.y = b.y = r->upperL.y;
   drawDashedHorizontalRun(sfc, &a, &b, color);
   a.y = b.y = r->lowerR.y;
   drawDashedHorizontalRun(sfc, &a, &b, color);
   a.y = r->upperL.y + 1;
   b.y = r->lowerR.y - 1;
   a.x = b.x = r->upperL.x;
   drawDashedVerticalRun(sfc, &a, &b, color);
   a.x = b.x = r->lowerR.x;
   drawDashedVerticalRun(sfc, &a, &b, color);
}

// a dashed run along x between two points, a dash every third pixel: it starts at
// the point with the smaller x and ends at the x of the other.
//@WRITTEN 0x004c12c8 drawDashedHorizontalRun
void drawDashedHorizontalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color)
{
   Point2I *first = p0->x < p1->x ? p0 : p1;
   Point2I pt = *first;
   Point2I *last = pt == *p0 ? p1 : p0;
   Point2I end = *last;
   for( ; pt.x <= end.x; pt.x += 3 )
      sfc->drawPoint2d(&pt, color);
}

// the same along y: it starts at the point with the smaller y and ends at the y of the other.
//@WRITTEN 0x004c1344 drawDashedVerticalRun
void drawDashedVerticalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color)
{
   Point2I *first = p0->y < p1->y ? p0 : p1;
   Point2I pt = *first;
   Point2I *last = pt == *p0 ? p1 : p0;
   Point2I end = *last;
   for( ; pt.y < end.y; pt.y += 3 )
      sfc->drawPoint2d(&pt, color);
}
}

// the check the shell's file-name dialogs run (the vehicle depot, the save game, the
// recording dialog and the input configuration call it).  A name that is missing or only white
// space posts string 0x1fe82 as $Dlg::Error and message 0x1adb4 to the canvas; one holding any of
// \ / : * ? " < > | posts string 0x1fe52 the same way.  The second test needs both the name and
// the canvas.
//@WRITTEN 0x004c13c4 validateShellFileName
bool validateShellFileName(const char *name, SimGui::Canvas *canvas)
{
   bool ok = name != NULL;
   if (ok)
   {
      int len = strlen(name);
      ok = false;
      for (int i = 0; i < len; i++)
         if (!isspace(name[i]))
         {
            ok = true;
            break;
         }
   }
   if (!ok)
   {
      Console->setVariable("Dlg::Error", SimTagDictionary::getString(IDSTR_ERR_NO_FILENAME));
      canvas->onMessage(NULL, IDDLG_ERROR);
      return false;
   }
   const char *badChars = "\\/:*?\"<>|\0";                             // the pool has the second NUL, nothing else refers to it
   if (name && canvas)
   {
      while (*badChars && ok)
         ok = strchr(name, *badChars++) == NULL;
      if (!ok)
      {
         Console->setVariable("Dlg::Error", SimTagDictionary::getString(IDSTR_ERR_INVALID_FILENAME));
         canvas->onMessage(NULL, IDDLG_ERROR);
      }
   }
   return ok;
}
