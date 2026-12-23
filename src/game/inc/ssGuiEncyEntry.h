#ifndef _SSGUIENCYENTRY_H_
#define _SSGUIENCYENTRY_H_

//
// ssGuiEncyEntry.h -- SimGui::GuiEncyEntry ('Gece', sizeof 0x214, constructor), one entry of the
// encyclopedia: a framed block of wrapped text.  Only the members below are written so far.
//

#include "simGuiActiveCtrl.h"
#include "simResource.h"
#include "g_font.h"
#include "g_bitmap.h"
#include "tVector.h"

namespace SimGui
{

class GuiEncyEntry : public ActiveCtrl
{
   typedef ActiveCtrl Parent;

   Int32 m_fontTag;                  // setFont's tag (the constructor starts at 0x251df)
   Int32 m_textTag;
   const char *m_text;               // what reflow wraps
   bool m_dirty;                     // cleared by the cancel message and by the constructor
   Resource<GFXFont> m_font;
   Resource<GFXBitmap> m_cornerBitmap;
   Int32 m_reserved;
   Int32 m_lineHeight;
   Vector<Int32> m_lineStart;        // offset of each wrapped line in m_text
   Vector<Int32> m_lineLen;          // length of each wrapped line
   Point2I m_margin;                 // (8, 4)
   Point2I m_pad;                    // (2, 3)
   Int32 m_textLift;                      // 1
   Int32 m_reservedTrailing;

   Int32 getMinYExtent()
   {
      Int32 numLines = m_lineStart.size();
      if( !numLines || !(bool) m_font )
         return 0;
      return ( numLines * m_font->getHeight() + ( numLines - 1 ) * m_lineHeight ) + m_margin.y + m_margin.y + m_pad.y + m_pad.y;
   }

   void reflow();
   void drawControlBorderBox( GFXSurface *sfc, const Point2I &offset );
   void drawFontTextAtIndent( GFXSurface *sfc, const Point2I &offset );
   void drawFontTextRow( GFXSurface *sfc, const Point2I &offset );
   void drawLabelWithBitmap( GFXSurface *sfc, const Point2I &offset );

public:
   GuiEncyEntry();
   void setFont( Int32 tag );
   void editResized();
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   bool onAdd();
   void onAction();

   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   void setEntry( Int32 date, const char *text );

   DECLARE_PERSISTENT( GuiEncyEntry );
};

}  // namespace SimGui

#endif
