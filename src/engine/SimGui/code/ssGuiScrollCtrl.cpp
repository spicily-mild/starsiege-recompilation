#include "ssInputBindList.h"

namespace SimGui
{
// ScrollCtrl's constructor and the two vtables: this tree's GuiScrollCtrl is the original GuiScrollCtrl.
//@WRITTEN 0x004e0b8c GuiScrollCtrl::GuiScrollCtrl
GuiScrollCtrl::GuiScrollCtrl()
{
}

// The hand cursor over a scroll bar region that is enabled: the region being dragged while the button is
// down, otherwise the one under the cursor.
//@WRITTEN 0x004e0ba8 GuiScrollCtrl::getMouseCursorTag
Int32 GuiScrollCtrl::getMouseCursorTag()
{
   Point2I mouse = root->getCursorPos();
   if( stateDepressed )
   {
      switch( curHitRegion )
      {
         case LeftArrow:
         case RightArrow:
         case LeftPage:
         case RightPage:
         case HorizThumb:
            if( hBarEnabled )
               return IDCUR_HAND;
            break;
         case UpArrow:
         case DownArrow:
         case UpPage:
         case DownPage:
         case VertThumb:
            if( vBarEnabled )
               return IDCUR_HAND;
      }
   }
   Point2I local = globalToLocalCoord( mouse );
   switch( findHitRegion( local ) )
   {
      case LeftArrow:
      case RightArrow:
      case LeftPage:
      case RightPage:
      case HorizThumb:
         if( hBarEnabled )
            return IDCUR_HAND;
         break;
      case UpArrow:
      case DownArrow:
      case UpPage:
      case DownPage:
      case VertThumb:
         if( vBarEnabled )
            return IDCUR_HAND;
   }
   return 0;
}

// The border (when there is one), the two scroll bars and the corner between them, then the children.
//@WRITTEN 0x004e0c9c GuiScrollCtrl::onRender
void GuiScrollCtrl::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( mbBoarder )
   {
      RectI r( offset.x, offset.y, offset.x + extent.x - 1, offset.y + extent.y - 1 );
      sfc->drawRect2d( &r, boarderColor );
      r.upperL.x++;
      r.upperL.y++;
      r.lowerR.x--;
      r.lowerR.y--;
   }
   if( hasVScrollBar )
      drawVScrollBar( sfc, offset );
   if( hasHScrollBar )
      drawHScrollBar( sfc, offset );
   if( hasVScrollBar && hasHScrollBar )
      drawScrollCorner( sfc, offset );
   renderChildControls( sfc, offset, updateRect );
}
}
