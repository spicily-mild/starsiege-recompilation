#ifndef _SSGUIVEHICON_H_
#define _SSGUIVEHICON_H_

//
// guiVehIcon.h -- SimGui::GuiVehIcon ('Gvin', sizeof 0x2e4, destructor (implicit), getClass),
// the vehicle icon of the single-player squad screen (SPMain.gui carries four, IDSMC_PLAYER_VEH and the
// three IDSMC_SQUAD_MATE_n_VEH).
// A GuiVehicleView that shows the squad member's vehicle as a slowly turning preview inside a frame drawn from the eight-pack corner bitmaps
// (IDPBA_EIGHT_PACK_CRNR); while the slot holds no vehicle it shows the ghost herc bitmap instead.  The control is active only while a vehicle
// is assigned (GuiSquadController sets it), a press posts IDSMC_BTN_VEH_EXCHANGE to the controller on the right button.
//
// The constructor is the factory's inline expansion: GuiVehicleView's, the vtable stores, the two resources and the flag cleared.
//

#include "ssShellControls.h"
#include "simGuiActiveCtrl.h"
#include "simResource.h"
#include "g_bitmap.h"
#include "g_barray.h"
#include "inspect.h"

#define VEH_ICON_EMPTY_BMP_FILTER      "IDBMP_*"

namespace SimGui
{

class GuiVehIcon : public GuiVehicleView
{
   typedef GuiVehicleView Parent;

public:
   Int32 m_emptyBmpTag;                  // the "Empty BMP Tag:" field (read, written, inspected); the tag of the bitmap shown while no vehicle is assigned
   Resource<GFXBitmap> m_emptyBitmap;    // the bitmap shown while no vehicle is assigned: the ghost herc by race (onAdd), the tag's bitmap once inspectRead loads one
   Resource<GFXBitmapArray> m_frames;    // the eight-pack corner frames (IDPBA_EIGHT_PACK_CRNR), every bitmap transparent
   bool m_pressed;                       // set by onAction, cleared by the message 3 the siblings answer with
   float m_heading;                      // the preview's heading: a random angle about pi, set by onAdd and restored by every setPreview
   Int32 m_frameStyle;                   // the "Frame Style" field (read, written, inspected)

   GuiVehIcon()
   {
      m_pressed = false;
      m_emptyBmpTag = 0;
      m_emptyBitmap = 0;
   }

   bool becomeFirstResponder() { return true; }

   DECLARE_PERSISTENT( GuiVehIcon );

   bool onAdd();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void onMouseEnter( const Event &event );
   void onMouseDown( const Event &event );
   void onAction();
   DWORD onMessage( SimObject *sender, DWORD msg );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );

   void setPreviewObject( SimObject *object );
   void setPreviewFromPersistentData( Int32 length, void *data );
   void setPreviewFromVehicleName( const char *name );

   void drawFrames( GFXSurface *sfc, Point2I offset );
};


}  // namespace SimGui

#endif
