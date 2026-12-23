//
// ssIRCListBox.cpp -- SimGui::GuiIRCListBox and its two subclasses (see inc/ssIRCListBox.h), the original range
// (the Vector<unsigned long> members that follow it are instantiated from the header).
//
#include "ssIRCListBox.h"
#include "fearGuiPopUpMenu.h"
#include "simTagDictionary.h"
#include "simGuiCanvas.h"
#include "ircClient.h"
#include "g_surfac.h"
#include "g_bitmap.h"
#include "g_font.h"
#include "simResource.h"
#include <string.h>
#include <ssTags.h>


namespace SimGui
{

// The menu entry bits are the pop-up's (SimGui::FLAGS): string 1, checked 2, disabled 4, separator 8.

//@WRITTEN 0x004c6a44 SimGui::GuiIRCListBox::GuiIRCListBox
GuiIRCListBox::GuiIRCListBox()
 : m_listKind( 0 )
{
}

//@WRITTEN 0x004c6a94 SimGui::GuiIRCListBox::~GuiIRCListBox
GuiIRCListBox::~GuiIRCListBox()
{
}

//@WRITTEN 0x004c6b80 SimGui::GuiIRCListBox::setListKind
void GuiIRCListBox::setListKind(Int32 kind)
{
   m_listKind = kind;
}

// onRender.  Nothing without entries.  The visible rows are the update rectangle's, clamped to the list; each
// is drawn at row height steps from the offset: the selected row filled (0xed with the focus, 0xee active, 0xf1 otherwise), an icon
// at 5 and an overlay at 0x11 if the row has them, then the text at 12 pixels per list kind in (the "Status" row shows the
// string with tag 0x20f76).  Every row but the selected one gets a line under it (0xf0) while it is inside the update rectangle.
//@WRITTEN 0x004c6b88 SimGui::GuiIRCListBox::onRender
void GuiIRCListBox::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( !entries.size() )
      return;
   int top    = updateRect.fMin.y - offset.y;
   int bottom = updateRect.fMax.y - offset.y;
   int first  = top / rowHeight;
   int last   = bottom / rowHeight;
   if( first >= entries.size() )
      first = entries.size() - 1;
   if( entries.size() <= last )
      last = entries.size() - 1;

   Resource<GFXBitmap> bmp;
   Point2I cell( offset.x, offset.y );
   cell.y += first * rowHeight;
   Point2I pt;
   Point2I pt2;

   for( int i = first; i <= last; i++ )
   {
      if( i == selected )
      {
         int color;
         if( root->getFirstResponder() == this )
            color = 0xed;
         else if( active )
            color = 0xee;
         else
            color = 0xf1;
         pt.set( cell.x + 2, cell.y + 1 );
         sfc->drawRect2d( &RectI( pt.x, pt.y, updateRect.fMax.x - 2, cell.y + rowHeight - 1 ), color );
      }
      if( m_rowIcons[ i ] )
      {
         pt.set( cell.x + 5, cell.y + textVPosDelta + 9 );
         bmp = SimResource::loadByTag( manager, m_rowIcons[ i ], true );
         sfc->drawBitmap2d( bmp, &pt, GFX_FLIP_NONE );
      }
      if( m_rowOverlays[ i ] )
      {
         pt.set( cell.x + 0x11, cell.y + textVPosDelta + 9 );
         bmp = SimResource::loadByTag( manager, m_rowOverlays[ i ], true );
         sfc->drawBitmap2d( bmp, &pt, GFX_FLIP_NONE );
      }
      pt.set( cell.x + m_listKind * 12 + 5, cell.y + textVPosDelta + 4 );
      GFXFont *font;
      if( i == selected && this == root->getFirstResponder() )
         font = hFontHL;
      else if( active )
         font = hFont;
      else
         font = hFontDisabled;
      if( bool( hFontHL ) && entries[ i ].text )
      {
         if( !strcmp( entries[ i ].text, "Status" ) )
            sfc->drawText_p( font, &pt, SimTagDictionary::getString( IDSTR_ADN_STATUS ) );
         else
            sfc->drawText_p( font, &pt, entries[ i ].text );
      }
      cell.y += rowHeight;
      pt = cell;
      pt.y--;
      pt2.set( updateRect.fMax.x - 1, pt.y );
      if( i != selected && updateRect.fMax.y > pt.y )
         sfc->drawLine2d( &pt, &pt2, 0xf0 );
   }
}

//@WRITTEN 0x004c6f98 SimGui::GuiIRCListBox::addListRowWithData
void GuiIRCListBox::addListRowWithData(const char *text, int icon, int overlay, DWORD flags)
{
   addEntryBack(text);
   m_rowIcons.push_back(icon);
   m_rowOverlays.push_back(overlay);
   m_rowFlags.push_back(flags);
}

//@WRITTEN 0x004c7020 SimGui::GuiIRCListBox::clearEntries
void GuiIRCListBox::clearEntries()
{
   GuiTextList::clearEntries();
   m_rowIcons.clear();
   m_rowOverlays.clear();
   m_rowFlags.clear();
}

// Slot 70, the Responder override: a right click goes straight to onMouseDown (slot 56).
//@WRITTEN 0x004c7044 SimGui::GuiIRCListBox::onRightMouseDown
void GuiIRCListBox::onRightMouseDown( const Event &event )
{
   onMouseDown( event );
}

// The nickname list's click menu (slot 71).  Inside the control and on a row, with the chat client's own channel and the user's own
// entry in it, a pop-up at the mouse with the operator / ignore / mute actions: an entry is greyed unless the user is an operator
// (and, for the actions on others, is not the row itself), and the checks follow the row's flag word and the channel's moderated bit.
//@WRITTEN 0x004c7050 SimGui::GuiIRCPeopleListBox::onRightMouseUp
void GuiIRCPeopleListBox::onRightMouseUp( const Event &event )
{
   bool same;
   IRCClient::Person *me;
   Point2I local = globalToLocalCoord( event.ptMouse );
   if( inHitArea( local ) )
   {
      IRCClient *client = IRCClient::find( manager );
      me = client->getMe();
      IRCClient::Channel *channel = client->findChannel( NULL );
      if( me && channel )
      {
         IRCClient::PersonInfo *info = channel->findPerson( me->nick );
         if( info && selected != -1 )
         {
            GuiPopUpMenu *menu = new GuiPopUpMenu;
            manager->addObject( menu );
            menu->onWake();
            menu->setPos( event.ptMouse );
            menu->appendMenu( ( ( !( info->flags & IRCClient::PERSON_OPERATOR ) || !stricmp( entries[ selected ].text, me->nick ) ) ? MENU_DISABLED : 0 ) | MENU_STRING,
                              IDIRC_MENUOPT_KICK, SimTagDictionary::getString( manager, IDSTR_KICK_USER ) );
            menu->appendMenu( ( ( info->flags & IRCClient::PERSON_OPERATOR ) ? 0 : MENU_DISABLED ) | MENU_STRING,
                              IDIRC_MENUOPT_BAN, SimTagDictionary::getString( manager, IDSTR_BAN_UNBAN_USER ) );
            menu->appendMenu( MENU_SEPARATOR, 0, NULL );
            same = !stricmp( entries[ selected ].text, me->nick );
            menu->appendMenu( ( same ? MENU_DISABLED : 0 ) | MENU_STRING,
                              IDIRC_MENUOPT_PRIVATE_CHAT, SimTagDictionary::getString( manager, IDSTR_PRIVATE_CHAT ) );
            menu->appendMenu( ( same ? MENU_DISABLED : 0 ) | MENU_STRING,
                              IDIRC_MENUOPT_PING_USER, SimTagDictionary::getString( manager, IDSTR_PING_USER ) );
            menu->appendMenu( ( same ? MENU_DISABLED : 0 ) | MENU_STRING,
                              IDIRC_MENUOPT_WHOIS_USER, SimTagDictionary::getString( manager, IDSTR_WHO_IS_THIS ) );
            menu->appendMenu( MENU_SEPARATOR, 0, NULL );
            menu->appendMenu( MENU_STRING | ( ( m_rowFlags[ selected ] & 8 ) ? MENU_CHECKED : 0 ) | ( same ? 0 : MENU_DISABLED ),
                              IDIRC_MENUOPT_AWAY, SimTagDictionary::getString( manager, IDSTR_AWAY_FROM_KEYBOARD ) );
            menu->appendMenu( MENU_STRING | ( ( m_rowFlags[ selected ] & 4 ) ? MENU_CHECKED : 0 ) | ( same ? MENU_DISABLED : 0 ),
                              IDIRC_MENUOPT_IGNORE, SimTagDictionary::getString( manager, IDSTR_IGNORE_USER ) );
            menu->appendMenu( MENU_SEPARATOR, 0, NULL );
            menu->appendMenu( MENU_STRING | ( ( m_rowFlags[ selected ] & 2 ) ? MENU_CHECKED : 0 ) | ( ( info->flags & IRCClient::PERSON_OPERATOR ) ? 0 : MENU_DISABLED ),
                              IDIRC_MENUOPT_OPER, SimTagDictionary::getString( manager, IDSTR_OPERATOR ) );
            menu->appendMenu( MENU_STRING | ( ( !( m_rowFlags[ selected ] & 2 ) && ( ( m_rowFlags[ selected ] & 1 ) || !( channel->flags & IRCClient::CHANNEL_MODERATED ) ) ) ? MENU_CHECKED : 0 )
                                | ( ( info->flags & IRCClient::PERSON_OPERATOR ) ? 0 : MENU_DISABLED ),
                              IDIRC_MENUOPT_SPKR, SimTagDictionary::getString( manager, IDSTR_SPEAKER ) );
            menu->appendMenu( ( ( !( m_rowFlags[ selected ] & 2 ) && !( m_rowFlags[ selected ] & 1 ) && ( channel->flags & IRCClient::CHANNEL_MODERATED ) ) ? MENU_CHECKED : 0 )
                                | ( MENU_STRING | ( ( ( info->flags & IRCClient::PERSON_OPERATOR ) && ( channel->flags & IRCClient::CHANNEL_MODERATED ) ) ? 0 : MENU_DISABLED ) ),
                              IDIRC_MENUOPT_SPEC, SimTagDictionary::getString( manager, IDSTR_SPECTATOR ) );
            root->pushDialogControl( menu, NULL );
         }
      }
   }
}

// The channel list's click menu (slot 71): leave / close entries, greyed on the status row or an empty channel.
//@WRITTEN 0x004c7438 SimGui::GuiIRCChannelListBox::onRightMouseUp
void GuiIRCChannelListBox::onRightMouseUp( const Event &event )
{
   bool live;
   Point2I local = globalToLocalCoord( event.ptMouse );
   if( inHitArea( local ) && selected != -1 )
   {
      IRCClient::Channel *channel = IRCClient::find( manager )->findChannel( NULL );
      live = ( channel && channel->members.size() > 0 ) || stricmp( entries[ selected ].text, "status" );
      GuiPopUpMenu *menu = new GuiPopUpMenu;
      manager->addObject( menu );
      menu->onWake();
      menu->setPos( event.ptMouse );
      menu->appendMenu( ( live ? 0 : MENU_DISABLED ) | MENU_STRING, IDIRC_MENUOPT_LEAVE, SimTagDictionary::getString( manager, IDSTR_LEAVE_ROOM ) );
      menu->appendMenu( MENU_SEPARATOR, 0, NULL );
      live = channel && channel->members.size() > 0;
      menu->appendMenu( ( live ? 0 : MENU_DISABLED ) | MENU_STRING, IDIRC_MENUOPT_INVITE, SimTagDictionary::getString( manager, IDSTR_INVITE_USER ) );
      menu->appendMenu( ( live ? 0 : MENU_DISABLED ) | MENU_STRING, IDIRC_MENUOPT_CHANNEL_PROPERTIES, SimTagDictionary::getString( manager, IDSTR_PROPERTIES ) );
      root->pushDialogControl( menu, NULL );
   }
}

};

// Registered under the original names, tags 'SGil' / 'Sicl' / 'Sipl' (static-init record), from outside
// the namespace as ssWaitRoomDelegate.cpp explains.
//@WRITTEN 0x004c7c0c SimGui::GuiIRCListBox::getClass
//@WRITTEN 0x004c7c7c SimGui::GuiIRCChannelListBox::getClass
//@WRITTEN 0x004c7c84 SimGui::GuiIRCPeopleListBox::getClass
