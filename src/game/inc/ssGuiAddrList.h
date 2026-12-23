#ifndef _SSGUIADDRLIST_H_
#define _SSGUIADDRLIST_H_

//
// ssGuiAddrList.h -- SimGui::GuiAddrList ('ESal', sizeof 0x308, constructor): a GuiTextList whose
// rows are two lines, the entry's data string over its text, with a marker bitmap beside the selected one.
//

#include "ssShellControls.h"

namespace SimGui
{

class GuiAddrList : public GuiTextList
{
   typedef GuiTextList Parent;

   Int32 m_markerTag;                  // ctor 0x27110
   Resource<GFXBitmap> m_marker;       // loaded from m_markerTag by setMarkerTag

   void setMarkerTag( Int32 tag );

public:
   GuiAddrList();
   void clearEntry( Entry *entry );
   void onWake();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   bool onAdd();

   DECLARE_PERSISTENT( GuiAddrList );
};

}  // namespace SimGui

#endif
