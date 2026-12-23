//--------------------------------------------------------------------------------------------
// ssGuiAddrList.cpp -- SimGui::GuiAddrList (inc/ssGuiAddrList.h): the two-line
// address list of the shell, after GuiTextList's module (ssTextList.cpp).  Three unreferenced
// file-scope list helpers follow its members.
//--------------------------------------------------------------------------------------------

#include <simBase.h>
#include "ssGuiAddrList.h"
#include "ssTags.h"
#include "simResource.h"
#include "simTagDictionary.h"
#include "g_surfac.h"
#include "g_bitmap.h"
#include "g_font.h"
#include <string.h>

#define ADDR_LIST_TEXT_INSET       13      // the row text's x inset
#define ADDR_LIST_TEXT_TOP_INSET   4       // the row text's y inset
#define ADDR_LIST_SECOND_INDENT    10      // the second line's extra x inset
#define ADDR_LIST_LINE_GAP         4       // between the two lines
#define ADDR_LIST_MARKER_DROP      0x14    // the marker sits this far below the row's top
#define ADDR_LIST_SEPARATOR_COLOR  0xf0    // palette index of the line under every row
#define ADDR_LIST_ROW_PADDING      4       // pixels added to the font height for a line
#define ADDR_LIST_ROW_MARGIN       6       // and around the two of them

namespace SimGui
{

// The entry's two strings are its own allocations: the text and the data string.
//@ 0x004e5c28
void GuiAddrList::clearEntry( Entry *entry )
{
   if( entry->text )
      delete[] entry->text;
   if( entry->data )
      delete[] (char *) entry->data;
}

//@ 0x004e5c4c
GuiAddrList::GuiAddrList()
{
   m_markerTag = IDBMP_LIST_ARROW;
   m_marker = (ResourceObject *) 0;
   noDuplicates = false;
}

// Once the font is loaded a row holds two of its lines.
//@ 0x004e5ca0
void GuiAddrList::onWake()
{
   if( (bool) hFont )
   {
      rowHeight = ( ( hFont->getHeight() + ADDR_LIST_ROW_PADDING ) << 1 ) + ADDR_LIST_ROW_MARGIN;
   }
}

// The rows the update rectangle touches: the data string, the text under it, the selected row's marker and a separator line.
//@ 0x004e5ce4
void GuiAddrList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( entries.size() == 0 || !(bool) m_marker )
      return;

   extent.y = getNumEntries() * rowHeight;
   Int32 top = updateRect.fMin.y - offset.y;
   Int32 bottom = updateRect.fMax.y - offset.y;
   Int32 first = top / rowHeight;
   Int32 last = bottom / rowHeight;
   if( first >= entries.size() )
      first = entries.size() - 1;
   if( entries.size() <= last )
      last = entries.size() - 1;

   Point2I rowAt( offset.x, offset.y );
   rowAt.y += first * rowHeight;
   Int32 i;
   Point2I at;
   Point2I lineEnd;
   for( i = first; i <= last; i++ )
   {
      at.set( rowAt.x + ADDR_LIST_TEXT_INSET, rowAt.y + textVPosDelta + ADDR_LIST_TEXT_TOP_INSET );
      if( i == selected && this == root->getFirstResponder() )
      {
         if( (bool) hFontHL && entries[ i ].text )
         {
            sfc->drawText_p( hFontHL, &at, entries[ i ].data );
            at.x += ADDR_LIST_SECOND_INDENT;
            at.y += hFontHL->getHeight() + ADDR_LIST_LINE_GAP;
            sfc->drawText_p( hFontHL, &at, entries[ i ].text );
         }
      }
      else
      {
         if( (bool) hFont && entries[ i ].text )
         {
            sfc->drawText_p( hFont, &at, entries[ i ].data );
            at.x += ADDR_LIST_SECOND_INDENT;
            at.y += hFontHL->getHeight() + ADDR_LIST_LINE_GAP;
            sfc->drawText_p( hFont, &at, entries[ i ].text );
         }
      }
      if( i == selected )
      {
         at.x = rowAt.x;
         at.y = rowAt.y + ADDR_LIST_MARKER_DROP;
         sfc->drawBitmap2d( m_marker, &at, GFX_FLIP_NONE );
      }
      rowAt.y += rowHeight;
      at = rowAt;
      at.x += m_marker->width + 3;
      at.y--;
      lineEnd.set( updateRect.fMax.x - 1, at.y );
      if( at.y < updateRect.fMax.y )
         sfc->drawLine2d( &at, &lineEnd, ADDR_LIST_SEPARATOR_COLOR );
   }
}

// Loads the marker bitmap named by the tag, keyed transparent; the tag is kept only when it loaded.
//@ 0x004e6034
void GuiAddrList::setMarkerTag( Int32 tag )
{
   if( manager )
   {
      ResourceManager *resourceManager = SimResource::get( manager );
      if( resourceManager )
      {
         const char *name = SimTagDictionary::getString( manager, tag );
         m_marker = resourceManager->load( name, true );
         if( m_marker.operator bool() )
         {
            m_marker->attribute |= BMA_TRANSPARENT;
            m_markerTag = tag;
         }
      }
   }
}

//@ 0x004e60d8
bool GuiAddrList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   setMarkerTag( m_markerTag );
   return true;
}

}  // namespace SimGui

// The four list helpers below are called from nowhere in the image; they are the module's own file-scope functions.
static void *selectTextListRowAndGetData( SimGui::GuiTextList *list, Int32 index );

// Adds `text` as a row of the list unless the row already holds `data` (compared without case); the row keeps its own copy of `data`.
//@ 0x004e60fc
static void renameListEntry( SimGui::GuiTextList *list, const char *data, const char *text )
{
   Int32 index = list->findEntry( text );
   if( index >= 0 )
   {
      if( stricmp( (const char *) selectTextListRowAndGetData( list, index ), data ) == 0 )
         return;
   }
   index = list->getNumEntries();
   list->addEntryBack( text );
   if( index != list->getNumEntries() )
   {
      char *copy = new char[ strlen( data ) + 1 ];
      strcpy( copy, data );
      list->entries[ list->getNumEntries() - 1 ].data = copy;
   }
}

// Replaces the selected row's data and text with copies of the arguments.
//@ 0x004e61a0
static void replaceSelectedEntry( SimGui::GuiTextList *list, const char *data, const char *text )
{
   Int32 row = list->selected;
   if( row >= 0 && row < list->getNumEntries() )
   {
      if( list->entries[ list->selected ].text )
         delete[] list->entries[ list->selected ].text;
      if( list->entries[ list->selected ].data )
         delete[] (char *) list->entries[ list->selected ].data;
      char *dataCopy = new char[ strlen( data ) + 1 ];
      strcpy( dataCopy, data );
      list->entries[ list->selected ].data = dataCopy;
      char *textCopy = new char[ strlen( text ) + 1 ];
      strcpy( textCopy, text );
      list->entries[ list->selected ].text = textCopy;
   }
}

//@ 0x004e62b0
static void selectTextListRow( SimGui::GuiTextList *list, Int32 index )
{
   list->setSelectedIndex( index );
   list->getSelectedText();
}

// Selects a row and answers its data word, null when the selection did not take.
//@ 0x004e62c4
static void *selectTextListRowAndGetData( SimGui::GuiTextList *list, Int32 index )
{
   list->setSelectedIndex( index );
   if( list->selected == -1 )
      return 0;
   return list->entries[ list->selected ].data;
}
