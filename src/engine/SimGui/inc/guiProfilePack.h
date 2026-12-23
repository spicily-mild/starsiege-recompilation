#ifndef _SSGUIPROFILEPACK_H_
#define _SSGUIPROFILEPACK_H_

#include <simGuiArrayCtrl.h>
#include <tVector.h>
#include <resManager.h>
#include <g_bitmap.h>
#include <g_barray.h>

namespace SimGui
{

class GuiProfilePack : public ArrayCtrl
{
   typedef ArrayCtrl Parent;

public:
   enum PackKind
   {
      PackKindFaces = 0,                          // faces\*.bmp, 0x6c pixel cells, two columns
      PackKindLogos = 1                           // logos\*.bmp, 0x36 pixel cells, four columns
   };

   struct CellItem
   {
      StringTableEntry name;
      Resource<GFXBitmap> bitmap;
   };

   Resource<GFXBitmapArray> m_frames;
   Vector<CellItem *> m_cells;
   bool  m_twoColumn;
   Int32 m_kind;

   GuiProfilePack();
   ~GuiProfilePack();

   bool onAdd();
   void onRemove();
   void onPreRender();
   void onMouseMove( const Event &event );
   bool cellSelected( Point2I cell );
   void onRenderCell( GFXSurface *sfc, Point2I offset, Point2I cell, bool selected, bool mouseOver );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   void freeCells();
   void loadCells( Int32 kind );
   static int __cdecl compareCellNames( const void *a, const void *b );
   void setTwoColumnMode( bool twoColumn );
   void selectCellByName( const char *name );
   const char *getSelectedCellName();

   DECLARE_PERSISTENT( GuiProfilePack );
};

}

#endif
