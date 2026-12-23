//
// guiTextWrap.h -- SimGui::GuiTextWrap, the 'Gftw' wrapped-text control the campaign shell screens build at run time.
// RTTI, constructor, destructor, base TextWrap (0x210).
//
// It is TextWrap with a highlight frame (hilite_crnr.bmp's array, loaded by onAdd), a mode flag and a key.  The briefing screen
// builds one per objective (message IDSPB_OBJ_ACTIVE_ARRAY, key = the objective's index) and one per drop point (a focusable entry, message
// IDSPB_DROP_POINT_TXT, key = the drop point's index).
//
// Virtual overrides ( against TextWrap's): 0 read, 1 write, 5 getClass, 7 destructor,
// 11 inspectRead, 12 inspectWrite, 13 onAdd, 30 onRender, 56 onMouseDown, 57 onMouseUp.
// All of them are defined in ssGuiTextWrap.cpp, which also registers the 'Gftw' tag.
//
#ifndef _SSGUITEXTWRAP_H_
#define _SSGUITEXTWRAP_H_

#include <simGuiTextWrap.h>
#include <simResource.h>
#include <g_bitmap.h>
#include <inspect.h>

namespace SimGui
{

class GuiTextWrap : public TextWrap
{
   typedef TextWrap Parent;

public:
   Resource<GFXBitmap> m_corner;                  // tag 0x2713a (hilite_crnr.bmp), loaded by onAdd; the focus frame's top left corner, flipped for the others
   bool  m_focusEntry;                            // ctor 0; set on a drop point entry, which onMouseDown focuses instead of acting on
   Int32 m_entryKey;                              // the objective or drop point index the entry stands for

   GuiTextWrap();

   DECLARE_PERSISTENT(GuiTextWrap);
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );

   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   bool onAdd();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void onMouseDown( const Event &event );
   void onMouseUp( const Event &event );
};

}

#endif
