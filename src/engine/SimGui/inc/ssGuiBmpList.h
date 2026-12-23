#ifndef _SSGUIBMPLIST_H_
#define _SSGUIBMPLIST_H_

#include "ssShellControls.h"
#include <g_bitmap.h>
#include <inspect.h>

namespace SimGui
{

// tag GCbl, sizeof 0x358 over GuiCellList's 0x2f4: slots 0
// read, 1 write, 5, 7 (destructor, the implicit one: the bitmap
// vector, then GuiCellList's), 11 inspectRead, 12 inspectWrite, 13 onAdd and 69 drawCell.  A cell
// list of the bitmaps a file pattern names, in the resource manager's volumes and on disk.
class GuiBmpList : public GuiCellList
{
   typedef GuiCellList Parent;
public:
   char                          pattern[Inspect::MAX_STRING_LEN + 1];   // 0x51 bytes
   Vector<Resource<GFXBitmap> >  bitmaps;

   DECLARE_PERSISTENT(GuiBmpList);
   GuiBmpList();
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);
   bool onAdd();
   void drawCell(GFXSurface *sfc, Int32 idx, Point2I pos);
   void loadBitmaps();
};

}  // namespace SimGui

#endif
