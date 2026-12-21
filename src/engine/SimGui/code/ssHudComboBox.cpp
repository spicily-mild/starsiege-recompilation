#include "ssInputBindList.h"
#include "ssTags.h"

namespace SimGui
{

//@WRITTEN 0x005157d8 HudComboPopUp::HudComboPopUp
HudComboPopUp::HudComboPopUp( GuiComboBox *combo )
 : GuiComboPopUp( combo )
{
   m_scrollBitmapTag = IDPBA_SCROLL_HUD;
   m_bitmapTag = IDBMP_HCB_POP_UP_CRNR;
   m_fillColor = 0xf7;
   m_borderColor = 0xf6;
}

// The HUD palette: its own bitmap tag, colours and fonts.
//@WRITTEN 0x0051581c HudComboBox::HudComboBox
HudComboBox::HudComboBox()
{
   m_bitmapTag = IDPBA_HCOMBO_BOX;
   m_focusedFrameColor = 0xf6;
   m_activeFrameColor = 0xf5;
   m_disabledFrameColor = 0xfb;
   m_activeFillColor = 0xf7;
   m_disabledFillColor = 0xf7;
   fontNameTag = IDFNT_HUD_HIGH_RES;
   fontNameTagHL = IDFNT_HUD_HIGH_RES;
   textVPosDelta = 0;
}


//@WRITTEN 0x00515890 HudComboBox::load
GuiComboPopUp *HudComboBox::load()
{
   return new HudComboPopUp( this );
}
}
