//
// ssPhoneList.cpp -- SimGui::GuiPhoneList and its scroll wrapper (the third list module).  See ssServerPhoneLists.h.
//
#include "ssServerPhoneLists.h"
#include <string.h>
#include <stdio.h>
#include <simResource.h>
#include "console.h"
#include "tagDictionary.h"
#include <g_font.h>
#include <g_bitmap.h>
#include <m_qsort.h>
#include "ssVehicleDefClasses.h"
#include "ssTags.h"
#include <grdFile.h>

// The comparator's two globals: the sort sets them, qsort's callback reads them.
// The list's columns by their header (m_columns[ n ].index and the sort column).
enum PhoneListColumn { PhoneColName = 0, PhoneColNumber };

static Int32 gPhoneSortColumn = 0;
static bool  gPhoneSortInc = true;

// The phone list's qsort callback: the sort column picks name or address, and ties always fall to the address.
//@WRITTEN 0x004e87cc comparePhoneListEntries
static int __cdecl comparePhoneListEntries( const void *pa, const void *pb )
{
   const SimGui::GuiPhoneList::Entry *a = (const SimGui::GuiPhoneList::Entry *) pa;
   const SimGui::GuiPhoneList::Entry *b = (const SimGui::GuiPhoneList::Entry *) pb;
   bool tie = false;
   bool less = true;
   int r;

   switch( gPhoneSortColumn )
   {
      case PhoneColName:
         r = stricmp( a->name, b->name );
         if( r == 0 )
            tie = true;
         else
            less = r < 0;
         break;
      case PhoneColNumber:
         r = stricmp( a->address, b->address );
         if( r == 0 )
            tie = true;
         else
            less = r < 0;
         break;
   }
   if( tie )
   {
      r = stricmp( a->address, b->address );
      if( r == 0 )
         return 0;
      less = r < 0;
   }
   if( less )
      return gPhoneSortInc ? -1 : 1;
   return gPhoneSortInc ? 1 : -1;
}

namespace SimGui
{

// The vector instance.
template class Vector< GuiPhoneList::Entry >;

// As the server list's, over two columns and the one marker bitmap.
//@WRITTEN 0x004e8888 SimGui::GuiPhoneList::GuiPhoneList
GuiPhoneList::GuiPhoneList()
 : pairs( 5 )
{
   m_numColumns = 2;
   m_fixed.set( 1, 0 );
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   tag = IDJNM_FLT_PHONE_LIST;
   m_rows = 0;
   m_prefPrefix = "$client::GFLPhoneList";
   m_selectedAddress = 0;
   m_sortInc = false;
}

// GuiFancyList::onAdd, the marker bitmap, the name and address columns, the saved sort.
//@WRITTEN 0x004e8918 SimGui::GuiPhoneList::onAdd
bool GuiPhoneList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_arrowBitmap = SimResource::loadByTag( manager, IDBMP_LIST_ARROW, true );
   m_arrowBitmap->attribute |= BMA_TRANSPARENT;

   Int32 col = 0;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_NAME ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLPhoneList0", 0x91 ) );
   m_columns[ col ].index = PhoneColName;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_PHONE_NUMBER ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLPhoneList1", 0x3c ) );
   m_columns[ col ].index = PhoneColNumber;
   col++;
   m_numColumns = col;

   m_sortColumn = Console->getIntVariable( "$client::GFLPhoneListSort", 0 );
   if( m_sortColumn >= m_numColumns )
      m_sortColumn = 0;
   m_sortInc = Console->getBoolVariable( "$client::GFLPhoneListSortInc", true );
   sortEntries();
   loadColumnOrder();
   return true;
}

// GuiFancyList::setSelected, then the kept address is replaced by a copy of the selected row's.
//@WRITTEN 0x004e8ad8 SimGui::GuiPhoneList::setSelected
void GuiPhoneList::setSelected( Int32 row )
{
   Parent::setSelected( row );
   delete [] m_selectedAddress;
   m_selectedAddress = 0;
   Int32 sel = m_selected;
   if( sel >= 0 && sel < m_rows )
      m_selectedAddress = strnew( pairs[ sel ].address );
}

// Selects the row whose address is the kept copy; with no such row nothing is selected and the copy is dropped.
//@WRITTEN 0x004e8b5c SimGui::GuiPhoneList::findStringPairEntryIndex
void GuiPhoneList::findStringPairEntryIndex()
{
   bool found = false;
   if( m_selectedAddress )
   {
      for( int i = 0; i < pairs.size(); i++ )
      {
         if( strcmp( m_selectedAddress, pairs[ i ].address ) == 0 )
         {
            m_selected = i;
            found = true;
            break;
         }
      }
   }
   if( !found )
   {
      m_selected = -1;
      delete [] m_selectedAddress;
      m_selectedAddress = 0;
   }
}

// Keeps a copy of the address (replacing the last one) and selects the row that has it.
//@WRITTEN 0x004e8bdc SimGui::GuiPhoneList::setControlStringCopy
void GuiPhoneList::setControlStringCopy( const char *address )
{
   delete [] m_selectedAddress;
   m_selectedAddress = strnew( address );
   findStringPairEntryIndex();
   setUpdate();
}

// Replaces the row with this address (name and address both re-copied), or appends a new one; then re-sorts.
//@WRITTEN 0x004e8c48 SimGui::GuiPhoneList::replaceStringPairEntry
void GuiPhoneList::replaceStringPairEntry( const char *name, const char *address )
{
   bool found = false;
   for( int i = 0; i < pairs.size(); i++ )
   {
      if( strcmp( pairs[ i ].address, address ) == 0 )
      {
         delete [] pairs[ i ].address;
         delete [] pairs[ i ].name;
         pairs[ i ].address = strnew( address );
         pairs[ i ].name = name ? strnew( name ) : 0;
         found = true;
         break;
      }
   }
   if( !found )
   {
      Entry e;
      e.address = strnew( address );
      e.name = name ? strnew( name ) : 0;
      pairs.push_back( e );
   }
   sortEntries();
}

//@WRITTEN 0x004e8e48 SimGui::GuiPhoneList::removeStringPairEntry
void GuiPhoneList::removeStringPairEntry( const char *address )
{
   for( int i = 0; i < pairs.size(); i++ )
   {
      if( strcmp( address, pairs[ i ].address ) == 0 )
      {
         int next;
         if( i + 1 < pairs.size() )
            next = i + 1;
         else
            next = i - 1;
         setSelected( next );
         delete pairs[ i ].name;
         delete pairs[ i ].address;
         pairs.erase( i );
         sortEntries();
         return;
      }
   }
}

//@WRITTEN 0x004e8f10 SimGui::GuiPhoneList::freeAddressBookPairs
void GuiPhoneList::freeAddressBookPairs()
{
   m_rows = 0;
   for( int i = 0; i < pairs.size(); i++ )
   {
      delete pairs[ i ].name;
      delete pairs[ i ].address;
   }
   pairs.clear();
   delete [] m_selectedAddress;
   m_selectedAddress = 0;
}


//@WRITTEN 0x004e8f6c SimGui::GuiPhoneList::sortEntries
void GuiPhoneList::sortEntries()
{
   m_rows = pairs.size();
   gPhoneSortColumn = m_sortColumn;
   gPhoneSortInc = m_sortInc;
   if( pairs.size() > 1 )
      m_qsort( pairs.address(), pairs.size(), sizeof( Entry ), comparePhoneListEntries );
   findStringPairEntryIndex();
   setUpdate();
}

// Column 0 is the name (with the marker bitmap on the selected row), column 1 the address.
//@WRITTEN 0x004e8fc8 SimGui::GuiPhoneList::drawEntry
void GuiPhoneList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   Resource<GFXFont> &fontRes = row == m_selected ? hFontHL : hFontDisabled;
   GFXFont *font = fontRes;
   const char *text = 0;

   switch( m_columns[ column ].index )
   {
      case PhoneColName:
      {
         Point2I pt( offset.x + 4, ( ( m_rowHeight - m_arrowBitmap->height ) >> 1 ) + offset.y );
         if( row == m_selected )
            sfc->drawBitmap2d( m_arrowBitmap, &pt );
         text = pairs[ row ].name;
         break;
      }
      case PhoneColNumber:
         text = pairs[ row ].address;
         break;
   }
   if( text && *text )
   {
      Point2I pt( m_arrowBitmap->width + 7, ( ( m_rowHeight - font->getHeight() ) >> 1 ) - 3 );
      pt.x += offset.x;
      pt.y += offset.y;
      sfc->drawText_p( font, &pt, text );
   }
   Parent::drawEntry( sfc, column, offset, row );
}


//@WRITTEN 0x004e911c SimGui::GuiPhoneScrollList::onWake
void GuiPhoneScrollList::onWake()
{
   GuiPhoneList *list = new GuiPhoneList;
   manager->addObject( list );
   replaceChildObject( list );
}
}
