#include "r_clip.h"
#include <dinput.h>
#include "soundFX.h"
#include "ssShellControls.h"
#include <simTerrain.h>

namespace SimGui
{
// The list's text sits two pixels up.
//@WRITTEN 0x004de0b0 GuiComboTextList::onAdd
bool GuiComboTextList::onAdd()
{
   if( !GuiTextList::onAdd() )
      return false;
   textVPosDelta = -2;
   return true;
}


//@WRITTEN 0x004de0d0 GuiComboTextList::clearEntry
void GuiComboTextList::clearEntry( Entry *entry )
{
   GuiTextList::clearEntry( entry );
}


//@WRITTEN 0x004de0d8 GuiComboTextList::setLastEntryDataWord
void GuiComboTextList::setLastEntryDataWord( void *data )
{
   if( getNumEntries() > 0 )
   {
      Int32 last = getNumEntries() - 1;
      entries.address()[ last ].data = data;
   }
}

// Row 0 is never answered (`selected > 0`), as in the original.
//@WRITTEN 0x004de104 GuiComboTextList::selectedServerRowDataWord
void *GuiComboTextList::selectedServerRowDataWord()
{
   if( selected > 0 )
      return entries[ selected ].data;
   return 0;
}

// The rows from the first to the last visible one (the update rectangle's) are drawn: the selected one with the highlight
// font, the others with the normal one, at x + 13, y + textVPosDelta + 4.  The control is as tall as its rows.
//@WRITTEN 0x004de120 GuiComboTextList::onRender
void GuiComboTextList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   Int32 bottom;
   Int32 first, last;
   if( entries.size() )
   {
      extent.y = getNumEntries() * rowHeight;
      Int32 maxY = updateRect.fMax.y;
      Int32 offsetY = offset.y;
      Int32 top = updateRect.fMin.y;
      bottom = maxY - offsetY;
      top -= offsetY;
      Int32 height;
      first = top / rowHeight;
      height = rowHeight;
      last = bottom / height;
      if( first >= entries.size() ) first = entries.size() - 1;
      if( entries.size() <= last ) last = entries.size() - 1;
      Point2I drawAt( offset.x, offsetY );
      drawAt.y += first * height;

      for( Int32 row = first; row <= last; row++ )
      {
         Point2I pos( drawAt.x + 13, drawAt.y + textVPosDelta + 4 );
         Point2I unreferencedPos;   // the original frame reserves this unreferenced 8-byte slot below pos
         if( row == selected )
         {
            if( (bool) hFontHL && entries[ row ].text )
               sfc->drawText_p( hFontHL, &pos, entries[ row ].text );
         }
         else if( (bool) hFont && entries[ row ].text )
            sfc->drawText_p( hFont, &pos, entries[ row ].text );
         drawAt.y += rowHeight;
      }
   }
}

// The owning combo box is kept; the scroll control and the list are made in onAdd.
//@WRITTEN 0x004de2bc GuiComboPopUp::GuiComboPopUp
GuiComboPopUp::GuiComboPopUp( GuiComboBox *combo )
{
   m_combo = combo;
   m_list = 0;
   m_scroll = 0;
   m_below = 1;
   m_scrollBitmapTag = IDPBA_SCROLL;
   m_bitmapTag = IDBMP_CB_POP_UP_CRNR;
   m_fillColor = 0xf0;
   m_borderColor = 0xef;
}

// The pop-up is sized to hold whole rows of the list: the scroll control takes the width and the largest whole number of rows
// that fits `maxHeight` (plus the two border pixels); if the list is shorter than that, the scroll control shrinks to the list (but not below
// `minHeight`) and the list takes the content's width.
//@WRITTEN 0x004de330 GuiComboPopUp::sizeToWholeRows
void GuiComboPopUp::sizeToWholeRows( Int32 width, Int32 minHeight, Int32 maxHeight )
{
   Int32 height = maxHeight;
   if( m_scroll && m_list )
   {
      Int32 rows = height / m_list->getRowHeight();
      if( rows )
         height = m_list->getRowHeight() * rows + 2;
      m_scroll->extent.set( width, height );
      m_size.set( width, height );
      m_scroll->onWake();
      RectI rect( 0, 0, m_scroll->getScrollContentCtrl()->extent.x - 1, m_scroll->getScrollContentCtrl()->extent.y - 1 );
      Int32 total = height - rect.len_y() + 1;
      total += m_list->getNumEntries() * m_list->getRowHeight();
      if( total < minHeight )
         total = minHeight;
      if( total < height )
      {
         m_scroll->extent.y = total;
         m_scroll->onWake();
         m_size.y = total;
      }
      m_list->extent.x = rect.len_x();
   }
}


//@WRITTEN 0x004de468 GuiComboPopUp::getPosition
void GuiComboPopUp::getPosition( Point2I *out )
{
   *out = m_size;
}

// The scroll control moves; the pop-up is marked for redraw.
//@WRITTEN 0x004de47c GuiComboPopUp::setPos
void GuiComboPopUp::setPos( Int32 x, Int32 y )
{
   if( m_scroll )
      m_scroll->position.set( x, y );
   setUpdate();
}

// The area redrawn around the scroll control: three pixels each way.
//@WRITTEN 0x004de49c GuiComboPopUp::onPreRender
void GuiComboPopUp::onPreRender()
{
   if( m_scroll )
   {
      Point2I pos = m_scroll->position;
      pos.x -= 3;
      pos.y -= 3;
      Point2I ext = m_scroll->extent;
      ext.x += 6;
      ext.y += 6;
      setUpdateRegion( pos, ext );
   }
}

// The frame of the drop-down: the update clip is the scroll control's rectangle grown by 3 / 2, a fill inside it, a
// three-sided outline (open towards the combo box) and the four corner bitmaps; the scroll control (the child) is drawn last.
//@WRITTEN 0x004de514 GuiComboPopUp::onRender
void GuiComboPopUp::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( m_scroll )
   {
      sfc->setFillMode( GFX_FILL_CONSTANT );
      sfc->setHazeSource( GFX_HAZE_NONE );
      sfc->setShadeSource( GFX_SHADE_NONE );
      sfc->setAlphaSource( GFX_ALPHA_NONE );
      RectI r( m_scroll->position.x - 3, m_scroll->position.y - 3,
               m_scroll->position.x + m_scroll->extent.x + 3, m_scroll->position.y + m_scroll->extent.y + 2 );
      sfc->setClipRect( &r );
      Point2I p1, q1, p2, q2, p3, q3;
      r.left()++;
      r.top()++;
      r.right() -= 2;
      r.bottom() -= 2;
      if( m_below == 1 )
         r.top()--;
      else
         r.bottom()++;
      sfc->drawRect2d_f( &r, m_fillColor );
      r.left()--;
      r.right()++;
      if( m_below == 1 )
      {
         r.bottom()++;
         p1 = r.upperL;
         q1.set( r.left(), r.bottom() - 2 );
         p2.set( r.left() + 2, r.bottom() );
         q2.set( r.right() - 2, r.bottom() );
         p3.set( r.right(), r.bottom() - 2 );
         q3.set( r.right(), r.top() );
      }
      else
      {
         r.top()--;
         p1.set( r.left(), r.bottom() );
         q1.set( r.left(), r.top() + 2 );
         p2.set( r.left() + 2, r.top() );
         q2.set( r.right() - 2, r.top() );
         p3.set( r.right(), r.top() + 2 );
         q3 = r.lowerR;
      }
      sfc->drawLine2d( &p1, &q1, m_borderColor );
      sfc->drawLine2d( &p2, &q2, m_borderColor );
      sfc->drawLine2d( &p3, &q3, m_borderColor );
      if( m_below == 1 )
      {
         p1.set( r.left(), r.bottom() - m_bitmap->height + 1 );
         sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_NONE );
         p1.x = r.right() - m_bitmap->width + 1;
         sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_X );
      }
      else
      {
         sfc->drawBitmap2d( m_bitmap, &r.upperL, GFX_FLIP_Y );
         p1.set( r.right() - m_bitmap->width + 1, r.top() );
         sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_XY );
      }
   }
   renderChildControls( sfc, offset, updateRect );
}

// (Responder onMouseDown.)
//@WRITTEN 0x004de910 GuiComboPopUp::onMouseDown
void GuiComboPopUp::onMouseDown( const Event & )
{
   if( m_combo )
      m_combo->closePopupAndApplySelection();
}

// (Responder onMessage: the message is returned.)
//@WRITTEN 0x004de924 GuiComboPopUp::onMessage
DWORD GuiComboPopUp::onMessage( SimObject *, DWORD msg )
{
   if( m_combo )
      m_combo->closePopupAndApplySelection();
   return msg;
}


//@WRITTEN 0x004de93c GuiComboPopUp::onRemove
void GuiComboPopUp::onRemove()
{
   m_combo = 0;
   Control::onRemove();
}

// A deleted object is forgotten by whichever of the combo, the list and the scroll control it was.
//@WRITTEN 0x004de94c GuiComboPopUp::onDeleteNotify
void GuiComboPopUp::onDeleteNotify( SimObject *object )
{
   if( object == m_combo )
      m_combo = 0;
   if( object == m_list )
      m_list = 0;
   if( object == m_scroll )
      m_scroll = 0;
   Control::onDeleteNotify( object );
}

// The scroll control (vertical bar always on, horizontal off) holds the list; the frame bitmap is loaded.
//@WRITTEN 0x004de988 GuiComboPopUp::onAdd
bool GuiComboPopUp::onAdd()
{
   if( !Control::onAdd() )
      return false;
   deleteNotify( m_combo );
   m_scroll = new GuiScrollCtrl;
   m_scroll->forceVScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
   m_scroll->forceHScrollBar = ScrollCtrl::ScrollBarAlwaysOff;
   m_scroll->willFirstRespond = false;
   manager->addObject( m_scroll );
   m_scroll->pbaTag = m_scrollBitmapTag;
   m_scroll->loadBitmapArray();
   addObject( m_scroll );
   m_bitmap = SimResource::loadByTag( manager, m_bitmapTag, true );
   m_bitmap->attribute |= BMA_TRANSPARENT;
   m_list = new GuiComboTextList;
   manager->addObject( m_list );
   m_scroll->addObject( m_list );
   m_list->message = IDSTR_STRING_DEFAULT;
   m_list->noDuplicates = true;
   return true;
}


//@WRITTEN 0x004deac8 GuiComboBox::GuiComboBox
GuiComboBox::GuiComboBox()
{
   onSelectedCursorTag = IDCUR_HAND;
   m_bitmapTag = IDPBA_COMBO_BOX;
   active = true;
   m_open = false;
   m_focusedFrameColor = 0xec;
   m_activeFrameColor = 0xee;
   m_disabledFrameColor = 0xf2;
   m_activeFillColor = 0xf0;
   m_disabledFillColor = 0xf4;
   fontNameTag = IDFNT_LUCIDA_9_2;
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   textVPosDelta = 0;
   m_popUp = 0;
}

// The rollover sound (when the control is active), then Responder's.
//@WRITTEN 0x004deb70 GuiComboBox::onMouseEnter
void GuiComboBox::onMouseEnter( const Event &event )
{
   if( active )
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   Responder::onMouseEnter( event );
}

// Two end caps from the bitmap array (state by active / focused / pressed) round a body drawn as a frame rectangle
// with a fill; the caption, or (when the text is empty) the string of the help tag, is drawn centred in the body in the label font, clipped to it.
//@WRITTEN 0x004deba8 GuiComboBox::onRender
void GuiComboBox::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   GFXBitmap *left;
   GFXBitmap *right;
   if( active )
   {
      left = m_bma->getBitmap( this == root->getFirstResponder() ? ( stateDepressed ? 3 : 2 ) : 1 );
      right = m_bma->getBitmap( this == root->getFirstResponder() ? ( stateDepressed ? 7 : 6 ) : 5 );
   }
   else
   {
      left = m_bma->getBitmap( 0 );
      right = m_bma->getBitmap( 4 );
   }

   RectI r( left->width + offset.x - 1, offset.y,
            offset.x + extent.x - left->width - right->width + 1, offset.y + extent.y - 1 );
   sfc->drawRect2d( &r, active ? ( root->getFirstResponder() == this ? m_focusedFrameColor : m_activeFrameColor ) : m_disabledFrameColor );
   r.left()++;
   r.top()++;
   r.right()--;
   r.bottom()--;
   sfc->drawRect2d_f( &r, active ? m_activeFillColor : m_disabledFillColor );
   sfc->drawBitmap2d( left, &offset, GFX_FLIP_NONE );
   Point2I drawAt( offset.x + extent.x - 1 - left->width, offset.y );
   sfc->drawBitmap2d( left, &drawAt, GFX_FLIP_X );
   drawAt.x -= right->width;
   sfc->drawBitmap2d( right, &drawAt, GFX_FLIP_NONE );
   if( strlen( text ) )
   {
      Resource<GFXFont> *pf = active ? ( stateDepressed ? &hFontHL : &hFont ) : &hFontDisabled;
      GFXFont *font = *pf;
      if( font )
      {
         Int32 textW = font->getStrWidth( text );
         Point2I tp( ( extent.x - left->width - left->width - right->width - textW ) >> 1, textVPosDelta );
         tp.x += offset.x;
         tp.y += offset.y;
         tp.x += left->width;
         Int32 boxLeft = offset.x + left->width;
         if( tp.x < boxLeft )
            tp.x = boxLeft;
         RectI clip;                                                             // the update rectangle, field by field
         clip.upperL = ( (const RectI *) &updateRect )->upperL;
         clip.lowerR = ( (const RectI *) &updateRect )->lowerR;
         clip.lowerR -= 1;                                                       // (inset by 1 for GFX, as ArrayCtrl::onRender)
         RectI box( boxLeft, offset.y, offset.x + extent.x - left->width - right->width - 1, offset.y + extent.y );
         if( rectClip( &box, &clip ) )
            sfc->setClipRect( &box );
         sfc->drawText_p( font, &tp, text );
      }
   }
   else if( (bool) m_font && helpTag )
   {
      const char *help = SimTagDictionary::getString( manager, helpTag );
      if( help )
      {
         Int32 textW = m_font->getStrWidth( help );
         Point2I tp( ( extent.x - left->width - left->width - right->width - textW ) >> 1, textVPosDelta );
         tp.x += offset.x;
         tp.y += offset.y;
         tp.x += left->width;
         sfc->drawText_p( m_font, &tp, help );
      }
   }
}

// The pop-up is made through virtual slot 68 and hidden from the delete-on-lose-content sweep; the frame bitmaps are loaded and the
// control is as tall as the first of them; the list takes the font tags; the label font is loaded.
//@WRITTEN 0x004df0e8 GuiComboBox::onAdd
bool GuiComboBox::onAdd()
{
   if( !SimpleText::onAdd() )
      return false;
   m_popUp = load();
   m_popUp->flags.clear( DeleteOnLoseContent );
   manager->addObject( m_popUp );
   deleteNotify( m_popUp );
   alignment = CenterJustify;
   reloadBitmapResourceFromTag( m_bitmapTag );
   if( (bool) m_bma )
      extent.y = m_bma->getBitmap( 0 )->height;
   getContentTextList()->setFont( fontNameTag );
   getContentTextList()->setFontHL( fontNameTagHL );
   getContentTextList()->onWake();
   m_font = SimResource::loadByTag( manager, IDFNT_LUCIDA_9_5, true );
   return true;
}

// The list takes the member font tags (not the argument), once the pop-up exists.
//@WRITTEN 0x004df20c GuiComboBox::setFont
void GuiComboBox::setFont( Int32 tag )
{
   SimpleText::setFont( tag );
   if( m_popUp )
      getContentTextList()->setFont( fontNameTag );
}

//@WRITTEN 0x004df238 GuiComboBox::setFontHL
void GuiComboBox::setFontHL( Int32 tag )
{
   SimpleText::setFontHL( tag );
   if( m_popUp )
      getContentTextList()->setFontHL( fontNameTag );                            // (the normal tag, as in the original: S31)
}

// The combo opens its pop-up: below the control when the screen has room for 0x80 more pixels, else above.
//@WRITTEN 0x004df264 GuiComboBox::setPos
void GuiComboBox::setPos()
{
   root->mouseUnlock();
   if( m_popUp )
   {
      SimCanvas *canvas = dynamic_cast<SimCanvas *>( manager->findObject( "simCanvas" ) );
      Point2I clientSize = canvas->getClientSize();
      bool below = true;
      Point2I global = localToGlobalCoord( Point2I( 0, 0 ) );
      if( global.y + extent.y + 0x80 > clientSize.y )
         below = false;
      if( below )
      {
         m_popUp->m_below = 1;
         m_popUp->setPos( global.x + 7, global.y + extent.y + 3 );
         m_popUp->sizeToWholeRows( extent.x - 15, 100, clientSize.y - 28 - global.y - extent.y );
      }
      else
      {
         m_popUp->m_below = 0;
         m_popUp->sizeToWholeRows( extent.x - 15, 100, global.y - 27 );
         Point2I size;
         m_popUp->getPosition( &size );
         m_popUp->setPos( global.x + 7, global.y - size.y - 2 );
      }
      root->pushDialogControl( m_popUp );
      root->tabNext();
      m_open = true;
   }
}

// The pop-up was the top dialog: its selection becomes the text, the pop-up is popped, the combo takes the focus back and sends its message.
//@WRITTEN 0x004df3d8 GuiComboBox::closePopupAndApplySelection
void GuiComboBox::closePopupAndApplySelection()
{
   root->mouseUnlock();
   if( root->getTopDialog() == m_popUp )
   {
      updateTextFromListSelection();
      root->popDialogControl();
      root->makeFirstResponder( this );
      m_open = false;
      Responder::onMessage( this, message );
   }
}


//@WRITTEN 0x004df434 GuiComboBox::getContentTextList
GuiTextList *GuiComboBox::getContentTextList()
{
   return m_popUp->m_list;
}

// The combo's displayed text becomes the pop-up list's selected row.
//@WRITTEN 0x004df444 GuiComboBox::updateTextFromListSelection
void GuiComboBox::updateTextFromListSelection()
{
   setText( m_popUp->m_list->getSelectedText() );
}

// The frame bitmap array is loaded by tag; its first eight bitmaps are made transparent.
// These volatile locals preserve the original saved-this/tag slots in Borland's call sequence;
// they are code-generation constraints, not recovered object qualifiers.
//@WRITTEN 0x004df468 GuiComboBox::reloadBitmapResourceFromTag
void GuiComboBox::reloadBitmapResourceFromTag( Int32 tag )
{
   GuiComboBox * volatile self;
   volatile Int32 bitmapTag = tag;
   self = this;
   if( self->manager )
   {
      ResourceManager *rm = SimResource::get( self->manager );
      if( rm )
      {
         const char *fileName = SimTagDictionary::getString( self->manager, bitmapTag );
         self->m_bma = rm->load( fileName, true );
         for( int i = 0; i < 8; i++ )
            self->m_bma->getBitmap( i )->attribute |= BMA_TRANSPARENT;
      }
   }
}


//@WRITTEN 0x004df528 GuiComboBox::onRemove
void GuiComboBox::onRemove()
{
   if( m_popUp )
      manager->deleteObject( m_popUp );
   Control::onRemove();
}


//@WRITTEN 0x004df548 GuiComboBox::onDeleteNotify
void GuiComboBox::onDeleteNotify( SimObject *object )
{
   if( object == m_popUp )
   {
      clearNotify( m_popUp );
      m_popUp = 0;
   }
   Control::onDeleteNotify( object );
}


//@WRITTEN 0x004df578 GuiComboBox::onAction
void GuiComboBox::onAction()
{
   setPos();
}

// (Responder onKeyDown.)  Escape and Alt+Up send the combo 0x1adb2 / 0x1adb1; any other key goes on.
//@WRITTEN 0x004df580 GuiComboPopUp::onKeyDown
void GuiComboPopUp::onKeyDown( const Event &event )
{
   switch( event.diKeyCode )
   {
      case DIK_UP:
         if( event.modifier & 0x30 )
         {
            m_combo->onMessage( this, IDDLG_OK );
            return;
         }
      case DIK_ESCAPE:
         m_combo->onMessage( this, IDDLG_CANCEL );
         return;
      default:
         Responder::onKeyDown( event );
   }
}
}
