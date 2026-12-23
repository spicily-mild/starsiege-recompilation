//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _SIMGUIPALETTECTRL_H_
#define _SIMGUIPALETTECTRL_H_

#include "simGuiCtrl.h"
#include "chunkedBitmap.h"
#include "inspect.h"

namespace SimGui
{

class PaletteCtrl : public Control
{
private:
   typedef Control Parent;

protected:
   Resource<GFXPalette> hPal;  

   Int32 palTag;
   virtual void loadPalette();

public:   
   PaletteCtrl();
   
   void inspectRead(Inspect *);
   void inspectWrite(Inspect *);
   
   void onWake();

   DECLARE_PERSISTENT(PaletteCtrl);
   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
};

// SimGui::GuiPaletteCtrl: the original RTTI name (sizeof 0x1b4 = PaletteCtrl's, so it adds no fields) of the control
// the 'ESpc' tag creates.  Its three statics are the GUI's palette installation, which the campaign screens call directly.
class GuiPaletteCtrl : public PaletteCtrl
{
public:
   DECLARE_PERSISTENT(GuiPaletteCtrl);
   void onWake();
   static void applyPalette(Canvas *canvas, Resource<GFXPalette> &pal);
   static void avoidBlackPaletteEntries(Resource<GFXPalette> &pal);
   static void applyReservedPaletteEntries(Resource<GFXPalette> &pal);
};

};

#endif //_SIMGUIPALETTECTRL_H_
