#include "simGame.h"
#include "simGuiPaletteCtrl.h"
#include "soundFX.h"
#include "ssShellControls.h"

namespace SimGui
{
// The 22 GUI colours applyReservedPaletteEntries writes over every shell palette: {index, r, g, b,
// pad} records, read from the image (stride 8, loop count 0x16).
struct ssReservedPaletteEntry
{
   Int32 index;
   UInt8 red, green, blue, pad;
};

static ssReservedPaletteEntry ssShellReservedPalette[22] =
{
   { 0xec, 0xff, 0xf4, 0x88, 0 }, { 0xed, 0xe1, 0xc1, 0x00, 0 }, { 0xee, 0xa5, 0x86, 0x00, 0 },
   { 0xef, 0x67, 0x4d, 0x07, 0 }, { 0xf0, 0x42, 0x36, 0x04, 0 }, { 0xf1, 0x87, 0x87, 0x87, 0 },
   { 0xf2, 0x5d, 0x5d, 0x5d, 0 }, { 0xf3, 0x46, 0x46, 0x46, 0 }, { 0xf4, 0x00, 0x00, 0x00, 0 },
   { 0xf5, 0x1e, 0xac, 0x00, 0 }, { 0xf6, 0x1a, 0x92, 0x00, 0 }, { 0xf7, 0x18, 0x30, 0x3f, 0 },
   { 0xf8, 0x00, 0x28, 0x54, 0 }, { 0xf9, 0x11, 0x22, 0x2d, 0 }, { 0xfa, 0x00, 0x4f, 0x9e, 0 },
   { 0xfb, 0x00, 0x39, 0x77, 0 }, { 0xeb, 0xff, 0x00, 0x00, 0 }, { 0xea, 0xff, 0x00, 0xff, 0 },
   { 0xe9, 0x00, 0x00, 0xff, 0 }, { 0xe8, 0xff, 0xff, 0x00, 0 }, { 0xfc, 0xc0, 0xc0, 0xc0, 0 },
   { 0xfd, 0x80, 0x80, 0x80, 0 },
};

// GuiPaletteCtrl::onWake (slot 44, over PaletteCtrl's).  Only on a
// control that has a canvas: the palette by tag into hPal, then installed through applyPalette.
//@WRITTEN 0x004e3370 GuiPaletteCtrl::onWake
void GuiPaletteCtrl::onWake()
{
   if (!root)
      return;
   hPal = SimResource::loadByTag(manager, palTag, true);
   applyPalette(root, hPal);
}

// (Also called by the campaign screen's builder, buildCampaignScreenControls).  The
// GUI's reserved colours, black lifted off the free entries, the canvas told its surface changed,
// then the world's palette set -- with transition -1 when $GUI::NoPalTrans is set, else 0.
//@WRITTEN 0x004e33c0 GuiPaletteCtrl::applyPalette
void GuiPaletteCtrl::applyPalette(Canvas *canvas, Resource<GFXPalette> &pal)
{
   if (!canvas || !(bool)pal)
      return;
   applyReservedPaletteEntries(pal);
   avoidBlackPaletteEntries(pal);
   canvas->surfaceChanged();
   if (Console->getBoolVariable("GUI::NoPalTrans", false))
      SimGame::get()->getWorld()->setPalette(pal, -1);
   else
      SimGame::get()->getWorld()->setPalette(pal, 0);
}

// entries 1..253 that are pure black become (1, 1, 1).
//@WRITTEN 0x004e3438 GuiPaletteCtrl::avoidBlackPaletteEntries
void GuiPaletteCtrl::avoidBlackPaletteEntries(Resource<GFXPalette> &pal)
{
   if (!(bool)pal)
      return;
   for (int i = 1; i < 0xfe; i++)
   {
      if (pal->palette[0].color[i].peRed < 1 && pal->palette[0].color[i].peGreen < 1 && pal->palette[0].color[i].peBlue < 1)
      {
         pal->palette[0].color[i].peRed   = 1;
         pal->palette[0].color[i].peGreen = 1;
         pal->palette[0].color[i].peBlue  = 1;
      }
   }
}

// the table above, red/green/blue of each entry (the flags byte untouched).
//@WRITTEN 0x004e3490 GuiPaletteCtrl::applyReservedPaletteEntries
void GuiPaletteCtrl::applyReservedPaletteEntries(Resource<GFXPalette> &pal)
{
   if ((bool)pal)
   {
      int i = 0;
      const ssReservedPaletteEntry *e = ssShellReservedPalette;
      for (; i < 22; i++, e++)
      {
         Int32 idx = e->index;
         pal->palette[0].color[idx].peRed   = e->red;
         pal->palette[0].color[idx].peGreen = e->green;
         pal->palette[0].color[idx].peBlue  = e->blue;
      }
   }
}

}

namespace SimGui
{
// GuiListLabel::GuiListLabel: SimpleText's, then the hand cursor (0x224d6 IDCUR_HAND)
// and active.
//@WRITTEN 0x004e34e0 GuiListLabel::GuiListLabel
GuiListLabel::GuiListLabel()
{
   active = true;
   onSelectedCursorTag = IDCUR_HAND;
}

}

namespace SimGui
{
// GuiListLabel::onMouseEnter (slot 68, Responder's): the rollover sound
// (0x708c8 IDSFX_ROLLOVER) for an active label, then Responder's.
//@WRITTEN 0x004e350c GuiListLabel::onMouseEnter
void GuiListLabel::onMouseEnter( const Event &event )
{
   if( active )
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   Responder::onMouseEnter( event );
}

}

namespace SimGui
{
// GuiListLabel::onAdd: fonts 0x24e03 IDFNT_FONTIS_10_4 and 0x24e02
// IDFNT_FONTIS_10_3 (highlight), text raised 3, before SimpleText's onAdd loads them.
//@WRITTEN 0x004e3544 GuiListLabel::onAdd
bool GuiListLabel::onAdd()
{
   fontNameTag   = IDFNT_FONTIS_10_4;
   fontNameTagHL = IDFNT_FONTIS_10_3;
   textVPosDelta = -3;
   if( !SimpleText::onAdd() )
      return false;
   return true;
}

}

namespace SimGui
{
// GuiListLabel::onRender (slot 30): with the font for the state (highlight while
// pressed), the box filled 0xf0 and outlined 0xee, the text 3 in and centred vertically.
//@WRITTEN 0x004e3578 GuiListLabel::onRender
void GuiListLabel::onRender( GFXSurface *sfc, Point2I offset, const Box2I & )
{
   Resource<GFXFont> &fontRes = stateDepressed ? hFontHL : hFont;
   GFXFont *font = fontRes;
   if( !font )
      return;
   RectI r( offset.x, offset.y, offset.x + extent.x - 1, offset.y + extent.y - 1 );
   sfc->drawRect2d_f( &r, 0xf0 );
   sfc->drawRect2d( &r, 0xee );
   Point2I at;
   at.x = offset.x + 3;
   at.y = offset.y + ( extent.y - font->getHeight() ) / 2 + textVPosDelta;
   sfc->drawText_p( font, &at, text );
}

}
