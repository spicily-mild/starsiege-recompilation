#include "simGame.h"
#include "guiBitmapCtrl.h"
#include "ssHudManager.h"

namespace SimGui
{
   // Gbmc = SimGui::GuiBitmapCtrl.  This was the ONLY unregistered create in a whole run, and it is
   // why the credits screen has an empty body: TheTeam.gui asks for a Gbmc, the create fails, the
   // control never enters the tree, and TheTeamDelegate::advanceTeamPictureFrame's
   // findControlWithTag(0x223c6) then finds nothing to load a photograph into.
   //
   // read() recovered from the original class's vtable slot 0: it reads TWO dwords, into
   // m_paletteFirst and m_paletteLast, then chains to the parent.  After m_paletteLast comes the end, which is exactly
   // the class size in the cast descriptor -- so those two fields are all it adds.
   //
   // Derived from this tree's BitmapCtrl, which is the nearest equivalent (registered separately as
   // SGbm).  If the parent record layout does not line up, read() will fail and ss_diag_read will
   // say so rather than the control silently vanishing again.
   // The original constructor starts the slice at 0..0x100: a picture that never reads its own slice installs
   // its whole palette (the constructor stores 0 and 0x100).
   GuiBitmapCtrl::GuiBitmapCtrl() : m_paletteFirst(0), m_paletteLast(0x100) {}

   //@WRITTEN 0x004c00d8 GuiBitmapCtrl::~GuiBitmapCtrl
   GuiBitmapCtrl::~GuiBitmapCtrl() {}

      // installPaletteRangeIntoWorld copies a range out of the bitmap's own palette into the
      // world's: each picture declares which slice of the 256 entries it owns (m_paletteFirst..m_paletteLast,
      // the last index, a compare against the count), so the GUI's own button and text colours are
      // left alone.  The bitmap handle arrives BY value (`ret 4`): the callee unlocks its own copy at 0x4c01f3.
      // It takes its own handle on the world palette (assignment unlocks the old one first), resets the
      // bitmap's cached palette index to -1, copies three bytes per entry (peRed, peGreen, peBlue -- the
      // peFlags byte belongs to the world's palette and is not touched), installs it and advances its
      // palette-state id through GFXPalette::notePaletteChanged.  No clamp of the range and no null checks
      // on the game or the world: the original routine has none.
      //@WRITTEN 0x004c010c GuiBitmapCtrl::installPaletteRangeIntoWorld
      void GuiBitmapCtrl::installPaletteRangeIntoWorld(Resource<GFXBitmap> hBitmap)
      {
         Resource<GFXPalette> hWorldPal;
         if (hBitmap->pPalette)
         {
            SimWorld *world = SimGame::get()->getWorld(SimGame::CLIENT);
            hWorldPal = world->getPalette();
            hBitmap->paletteIndex = 0xFFFFFFFF;
            for (Int32 i = m_paletteFirst; i <= (Int32)m_paletteLast; i++)
            {
               hWorldPal->palette[0].color[i].peRed   = hBitmap->pPalette->palette[0].color[i].peRed;
               hWorldPal->palette[0].color[i].peGreen = hBitmap->pPalette->palette[0].color[i].peGreen;
               hWorldPal->palette[0].color[i].peBlue  = hBitmap->pPalette->palette[0].color[i].peBlue;
            }
            SimGame::get()->getWorld(SimGame::CLIENT)->setPalette(hWorldPal, -1);
            hWorldPal->notePaletteChanged();
         }
      }

      // BitmapCtrl::setBitmap() for the control's own bitmap name, then, when the picture loaded, its palette slice.
      // Nothing in the original image calls it.  The handle goes by value (the lock count is bumped for the callee's copy).
      //@ 0x004c0214
      void GuiBitmapCtrl::setBitmap()
      {
         BitmapCtrl::setBitmap();
         if (bool(hBmp))
            installPaletteRangeIntoWorld(hBmp);
      }

      // GuiBitmapCtrl::load is setBitmap PLUS the palette install -- the install is what
      // BitmapCtrl alone does not do, which is why a photograph drawn through setBitmap has correct
      // structure and wrong colours.  DO NOT read hBmp here: BitmapCtrl::setBitmap hands any bitmap
      // wider or taller than 256 to a ChunkedBitmap and unlocks hBmp, so for the 612x406 photographs
      // hBmp is null on success.  The install works from an independent handle: loadByName leaves the
      // resource locked and this Resource unlocks it on scope exit.
      //@WRITTEN 0x004c0264 GuiBitmapCtrl::load
      void GuiBitmapCtrl::load(const char *in_name)
      {
         BitmapCtrl::setBitmap(in_name);
         Resource<GFXBitmap> hPal = SimResource::loadByName(manager, in_name, true);
         if ((bool)hPal)
         {
            installPaletteRangeIntoWorld(hPal);
            hPal.unlock();
         }
      }

      // The palette slice as two Int32 rows.  Read keeps the old slice
      // unless first >= 0, last <= 0x100 and first <= last.
      //@WRITTEN 0x004c02ec GuiBitmapCtrl::inspectRead
      void GuiBitmapCtrl::inspectRead(Inspect *insp)
      {
         BitmapCtrl::inspectRead(insp);
         Int32 first;
         Int32 last;
         insp->read(IDITG_PALETTE_START, first);
         insp->read(IDITG_PALETTE_END, last);
         if (first >= 0 && last <= 0x100 && first <= last)
         {
            m_paletteFirst = first;
            m_paletteLast = last;
         }
      }

      //@WRITTEN 0x004c035c GuiBitmapCtrl::inspectWrite
      void GuiBitmapCtrl::inspectWrite(Inspect *insp)
      {
         BitmapCtrl::inspectWrite(insp);
         insp->write(IDITG_PALETTE_START, (Int32) m_paletteFirst);
         insp->write(IDITG_PALETTE_END, (Int32) m_paletteLast);
      }

   Persistent::Base::Error GuiBitmapCtrl::read(StreamIO &sio, int version, int user)
   {
      sio.read(&m_paletteFirst);
      sio.read(&m_paletteLast);
      return BitmapCtrl::read(sio, version, user);
   }

   //@ 0x004c0414
   Persistent::Base::Error GuiBitmapCtrl::write(StreamIO &sio, int version, int user)
   {
      sio.write(m_paletteFirst);
      sio.write(m_paletteLast);
      return BitmapCtrl::write(sio, version, user);
   }
}
