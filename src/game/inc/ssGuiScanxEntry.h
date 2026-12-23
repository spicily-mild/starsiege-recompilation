#ifndef _SSGUISCANXENTRY_H_
#define _SSGUISCANXENTRY_H_

//
// ssGuiScanxEntry.h -- SimGui::GuiScanxEntry ('Gsxe', sizeof 0x218),
// one entry of the scan-X list: the entry's state icon, a date line and wrapped text in a frame.  A sibling
// of GuiEncyEntry (ssGuiEncyEntry.h) with an icon bitmap in front of the corner bitmap. 
//

#include "simGuiActiveCtrl.h"
#include "simResource.h"
#include "g_font.h"
#include "g_bitmap.h"
#include "tVector.h"

namespace SimGui
{

class GuiScanxEntry : public ActiveCtrl
{
   typedef ActiveCtrl Parent;

   Int32 m_fontTag;                  // setFont's tag
   Int32 m_textTag;                  // the date shown on the first line
   const char *m_text;               // what reflow wraps
   bool m_dirty;                     // the frame is drawn while set; cleared by the cancel message
   Resource<GFXFont> m_font;
   Resource<GFXBitmap> m_iconBitmap; // the state icon, chosen by setEntry
   Resource<GFXBitmap> m_cornerBitmap; // the frame's corner
   Int32 m_reserved;
   Int32 m_lineHeight;               // extra space between lines
   Vector<Int32> m_lineStart;        // offset of each wrapped line in m_text
   Vector<Int32> m_lineLen;          // length of each wrapped line
   Point2I m_margin;                 // (4, 6)
   Point2I m_pad;                    // (0, 1)
   Int32 m_baselineAdjust;           // 4
   Int32 m_reservedTrailing;

   Int32 getMinYExtent();
   void reflow();
   void drawIconAtMargin( GFXSurface *sfc, const Point2I &offset );
   void drawDateAtIndent( GFXSurface *sfc, const Point2I &offset );
   void drawFontTextRow( GFXSurface *sfc, const Point2I &offset );
   void drawLabelWithBitmap( GFXSurface *sfc, const Point2I &offset );

public:
   GuiScanxEntry();
   void setEntry( Int32 type, Int32 date, const char *text );
   void editResized();
   void setFont( Int32 tag );
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   bool onAdd();
   void onAction();
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );

   DECLARE_PERSISTENT( GuiScanxEntry );
};

}  // namespace SimGui

#endif
