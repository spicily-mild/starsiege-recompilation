
#include "ssGuiBmpList.h"

namespace SimGui
{
void drawRoundedFrame(GFXSurface *sfc, const RectI *r, DWORD color);
}

namespace SimGui
{
// GuiBmpList::GuiBmpList: GuiCellList's, the vector (block 5), no pattern, the hand
// cursor (0x224d6 IDCUR_HAND).
//@WRITTEN 0x004e9a74 GuiBmpList::GuiBmpList
GuiBmpList::GuiBmpList()
   : bitmaps(5)
{
   pattern[0]          = '\0';
   onSelectedCursorTag = IDCUR_HAND;
}

// GuiBmpList::onAdd: SimpleText's, then the bitmaps.
//@WRITTEN 0x004e9ab0 GuiBmpList::onAdd
bool GuiBmpList::onAdd()
{
   if (!Parent::onAdd())
      return false;
   loadBitmaps();
   return true;
}

// with a pattern and a resource manager, every resource the manager matches and then
// every file FindFirstFile matches is loaded and kept when it loads (the find handle is not
// closed), and the cell count becomes the bitmaps'.
//@WRITTEN 0x004e9ad0 GuiBmpList::loadBitmaps
void GuiBmpList::loadBitmaps()
{
   if (!pattern[0])
      return;
   ResourceManager *rm = SimResource::get(manager);
   if (!rm)
      return;
   Resource<GFXBitmap> bmp;
   FindMatch match(pattern, 256);
   SimResource::get(manager)->findMatches(&match);
   for (int i = 0; i < match.numMatches(); i++)
   {
      bmp = rm->load(match.matchList[i], true);
      if (bool(bmp))
      {
         bitmaps.increment();
         new(&bitmaps.last()) Resource<GFXBitmap>;
         bitmaps.last() = bmp;
      }
   }
   WIN32_FIND_DATA data;
   HANDLE find = FindFirstFile(pattern, &data);
   if (find != INVALID_HANDLE_VALUE)
   {
      do
      {
         bmp = rm->load(data.cFileName, true);
         if (bool(bmp))
         {
            bitmaps.increment();
            new(&bitmaps.last()) Resource<GFXBitmap>;
            bitmaps.last() = bmp;
         }
      } while (FindNextFile(find, &data));
   }
   setCellCount(bitmaps.size());
}

// GuiBmpList::drawCell: the cell's bitmap at its corner, then the clipped
// frame twice, the second one pixel inside -- 0xf1 round the selection, 0xec round the rest.
//@WRITTEN 0x004e9d9c GuiBmpList::drawCell
void GuiBmpList::drawCell(GFXSurface *sfc, Int32 idx, Point2I pos)
{
   RectI r(pos.x, pos.y, pos.x + cellSize.x - 2, pos.y + cellSize.y - 2);
   sfc->drawBitmap2d(bitmaps[idx], &pos);
   drawRoundedFrame(sfc, &r, idx == selected ? 0xf1 : 0xec);
   r.upperL.x++;
   r.upperL.y++;
   r.lowerR.x--;
   r.lowerR.y--;
   drawRoundedFrame(sfc, &r, idx == selected ? 0xf1 : 0xec);
}

// GuiBmpList::write: the cell size and the pattern as raw bytes (8, 0x51),
// then GuiCellList's.
//@WRITTEN 0x004e9e5c GuiBmpList::write
Persistent::Base::Error GuiBmpList::write(StreamIO &sio, int version, int user)
{
   sio.write(sizeof(cellSize), &cellSize);
   sio.write(sizeof(pattern), pattern);
   return Parent::write(sio, version, user);
}

// GuiBmpList::read: the cell size and the pattern as raw bytes (8, 0x51),
// then GuiCellList's.
//@WRITTEN 0x004e9ea8 GuiBmpList::read
Persistent::Base::Error GuiBmpList::read(StreamIO &sio, int version, int user)
{
   sio.read(sizeof(cellSize), &cellSize);
   sio.read(sizeof(pattern), pattern);
   return Parent::read(sio, version, user);
}

// GuiBmpList::inspectWrite: GuiCellList's, the cell size and the pattern,
// both under tag 0x10c8fd.
//@WRITTEN 0x004e9ef4 GuiBmpList::inspectWrite
void GuiBmpList::inspectWrite(Inspect *insp)
{
   Parent::inspectWrite(insp);
   insp->write(IDITG_ENUMERATE_LIST, cellSize);
   insp->write(IDITG_ENUMERATE_LIST, pattern);
}

// GuiBmpList::inspectRead: GuiCellList's, the cell size and the pattern
// under tag 0x10c8fd, then the bitmaps loaded again.
//@WRITTEN 0x004e9f84 GuiBmpList::inspectRead
void GuiBmpList::inspectRead(Inspect *insp)
{
   Parent::inspectRead(insp);
   insp->read(IDITG_ENUMERATE_LIST, cellSize);
   insp->read(IDITG_ENUMERATE_LIST, pattern);
   loadBitmaps();
}
}
