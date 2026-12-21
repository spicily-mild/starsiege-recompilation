#ifndef _SS_GUI_BITMAP_CTRL_H_
#define _SS_GUI_BITMAP_CTRL_H_

#include "simGuiBitmapCtrl.h"

namespace SimGui
{

// SimGui::GuiBitmapCtrl -- persistent tag 'Gbmc' (static initialiser registers TaggedClass<SimGui::GuiBitmapCtrl>),
// sizeof 0x1d4, base BitmapCtrl.  It adds the slice of the picture's own palette that load() installs into the world palette; read()
// (vtable slot 0) reads the two words and chains to the parent.  The definitions are in simGuiPersTags.cpp.
class GuiBitmapCtrl : public BitmapCtrl
{
   typedef BitmapCtrl Parent;

public:
   UInt32 m_paletteFirst;                         // first palette index the picture installs
   UInt32 m_paletteLast;                          // the last index (inclusive)

   GuiBitmapCtrl();
   ~GuiBitmapCtrl();                              // empty (the vptr stores before the base call)
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   void setBitmap();                              // the base's, then the palette-range install (hides the base overloads)
   void installPaletteRangeIntoWorld( Resource<GFXBitmap> hBitmap );   // copies the picture's palette slice into the world palette
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   void load( const char *name );                 // setBitmap plus the palette-range install
   DECLARE_PERSISTENT( GuiBitmapCtrl );
};

}

#endif
