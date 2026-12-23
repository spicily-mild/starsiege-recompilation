//
// ssHudCloseBox.cpp -- SimGui::HudCloseBox (its own unit), and the
// HudSimpleText cursor-tag override that sits among its functions.  A unit of its own: the adjustor
// thunks of HudBitmapCtrl (HudBitmapCtrl::3$vsn) end ssHudCtrls.cpp's text before it, its
// own end this one, and its _DATA holds nothing but HudCloseBox's virtual table (laid out
// after HudBitmapCtrl's). Layout: SimGui/inc/ssHudControls.h.
//
// Production convention (-pr): `this` and the first argument in registers.
//
#include <ssHudControls.h>
#include <ssTags.h>
#include <simGuiCanvas.h>
#include <g_surfac.h>

namespace SimGui
{

//---------------------------------------------------------------------------------------------
// HudSimpleText(), the vtables, the cursor tag, active, m_targetControlTag.
//@WRITTEN 0x0050db98 SimGui::HudCloseBox::HudCloseBox
HudCloseBox::HudCloseBox()
{
   setSelectedCursorTag( IDCUR_HAND );
   active = true;
   m_targetControlTag = 0;
}

//---------------------------------------------------------------------------------------------
// The tag of the control this box closes.
//@WRITTEN 0x0050dbcc SimGui::HudCloseBox::setTargetTag
void HudCloseBox::setTargetTag( Int32 tag )
{
   m_targetControlTag = tag;
}

//---------------------------------------------------------------------------------------------
// Click: the target control under the canvas content control, if it is a
// HudMtrCtrl, is told to hide (a virtual, mode 1).
//@WRITTEN 0x0050dbd4 SimGui::HudCloseBox::onAction
void HudCloseBox::onAction()
{
   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
      root->getContentControl()->findControlWithTag( m_targetControlTag ) );
   if( meter )
      meter->setHudDisplayMode( 1 );
}

//---------------------------------------------------------------------------------------------
// Draw the outline and two diagonals;
// hover or press selects the active color.
//@WRITTEN 0x0050dc24 SimGui::HudCloseBox::onRender
void HudCloseBox::onRender( GFXSurface *sfc, Point2I offset, const Box2I & /*updateRect*/ )
{
   const Int32 color = ( stateOver || stateDepressed )
      ? SS_HUD_CLOSE_BOX_COLOR_ACTIVE
      : SS_HUD_CLOSE_BOX_COLOR_IDLE;
   RectI outline( offset.x, offset.y, offset.x + extent.x - 1, offset.y + extent.y - 1 );
   sfc->drawRect2d( &outline, color );
   sfc->drawLine2d( &outline.upperL, &outline.lowerR, color );
   Int32 swapY = outline.upperL.y;                      // the second diagonal reuses the rect's corners
   outline.upperL.y = outline.lowerR.y;
   outline.lowerR.y = swapY;
   sfc->drawLine2d( &outline.upperL, &outline.lowerR, color );
}

}  // namespace SimGui
