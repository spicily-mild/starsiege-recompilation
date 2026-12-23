#include "simGuiDelegate.h"
#include <grdFile.h>                // the .sae/.dtb/.dtf default-argument literals start the pool
#include "simGuiTextEdit.h"
#include "joinDelegate.h"
#include "ircClient.h"
#include "simGame.h"

extern const char ssGameVersion[];

namespace Net
{
struct Addr;
extern Vector<Addr> timedoutList;
extern bool g_joinDelegateOpen;
}

void startShellMusic();

namespace SimGui
{


//@WRITTEN 0x005378c8 initThreeVectorsOfFive
AddressBook::AddressBook() : internetList( 5 ), phoneList( 5 ), ipxList( 5 )
{
}

//@WRITTEN 0x005378f4 ~AddressBook
AddressBook::~AddressBook()
{
   clearLists();
}

//@ 0x00537940
bool AddressBook::readQuotedField( StreamIO *sio, char *buffer, int size )
{
   char c;

   for( ;; )
   {
      if( sio->read( 1, &c ) )
      {
         if( c == '"' )
            break;
      }
      else
         return false;
   }

   int limit = size - 1;
   int i;
   for( i = 0; i < limit; i++ )
   {
      if( !sio->read( 1, &c ) || c == '"' )
         break;
      buffer[ i ] = c;
   }
   buffer[ i ] = 0;
   return true;
}

enum AddressTransport              // m_browseMode too; classifyAddressTransport: the "IP:", "MODEM:" and "IPX:" prefixes (serial and none are kept by no list)
{
   AddressInternet = 0,
   AddressPhone = 1,
   AddressSerial = 2,
   AddressIpx = 3,
   AddressNone = 4                // the browse mode before a connection type is picked
};

//@WRITTEN 0x005379c4 classifyAddressTransport
int classifyAddressTransport( const char *address )
{
   int length = strlen( address );

   if( length > 3 && !strnicmp( address, "IP:", 3 ) )
      return AddressInternet;
   if( length > 4 && !strnicmp( address, "IPX:", 4 ) )
      return AddressIpx;
   if( length > 6 && !strnicmp( address, "MODEM:", 6 ) )
      return AddressPhone;
   return 4;
}

// Adds the entry to the list its address belongs to; an address already listed keeps its entry (and takes the new flag when
// setFlag).  Addresses of no kept kind (2, 4) are refused.
//@WRITTEN 0x00537a3c addAddressBookEntry
bool AddressBook::addEntry( const char *name, const char *address, bool flag, bool setFlag )
{
   int type = classifyAddressTransport( address );
   if( type == 4 || type == 2 )
      return false;

   Entry *old = findEntry( address );
   if( old )
   {
      delete[] old->name;
      old->name = name ? strnew( name ) : 0;
      if( setFlag )
         old->flag = flag;
      return true;
   }

   Entry entry;
   entry.name = name ? strnew( name ) : 0;
   entry.address = strnew( address );
   entry.flag = flag;
   switch( type )
   {
      case AddressInternet:
         internetList.push_back( entry );
         break;
      case AddressPhone:
         phoneList.push_back( entry );
         break;
      case AddressIpx:
         ipxList.push_back( entry );
         break;
   }
   return true;
}

//@WRITTEN 0x00537c34 addAddressToRecentList
void AddressBook::removeEntryByAddress( const char *address )
{
   int i;
   int type = classifyAddressTransport( address );
   if( type == 4 || type == 2 )
      return;

   switch( type )
   {
      case AddressInternet:
         for( i = 0; i < internetList.size(); i++ )
            if( !strcmp( address, internetList[ i ].address ) )
            {
               delete[] internetList[ i ].address;
               delete[] internetList[ i ].name;
               internetList.erase( i );
               return;
            }
         break;
      case AddressPhone:
         for( i = 0; i < phoneList.size(); i++ )
            if( !strcmp( address, phoneList[ i ].address ) )
            {
               delete[] phoneList[ i ].address;
               delete[] phoneList[ i ].name;
               phoneList.erase( i );
               return;
            }
         break;
      case AddressIpx:
         for( i = 0; i < ipxList.size(); i++ )
            if( !strcmp( address, ipxList[ i ].address ) )
            {
               delete[] ipxList[ i ].address;
               delete[] ipxList[ i ].name;
               ipxList.erase( i );
               return;
            }
         break;
   }
}

//@WRITTEN 0x00537e38 clearAddressBookLists
void AddressBook::clearLists()
{
   clearList( 0 );
   clearList( 3 );
   clearList( 1 );
}

//@WRITTEN 0x00537e60 clearAddressBookList
void AddressBook::clearList( Int32 which )
{
   int i;

   switch( which )
   {
      case AddressInternet:
         for( i = 0; i < internetList.size(); i++ )
         {
            delete[] internetList[ i ].address;
            delete[] internetList[ i ].name;
         }
         internetList.clear();
         break;
      case AddressPhone:
         for( i = 0; i < phoneList.size(); i++ )
         {
            delete[] phoneList[ i ].address;
            delete[] phoneList[ i ].name;
         }
         phoneList.clear();
         break;
      case AddressIpx:
         for( i = 0; i < ipxList.size(); i++ )
         {
            delete[] ipxList[ i ].address;
            delete[] ipxList[ i ].name;
         }
         ipxList.clear();
         break;
   }
}

//@WRITTEN 0x00537f0c findAddressBookEntry
AddressBook::Entry *AddressBook::findEntry( const char *address )
{
   int i;
   int type = classifyAddressTransport( address );
   if( type == 4 || type == 2 )
      return 0;

   switch( type )
   {
      case AddressInternet:
         for( i = 0; i < internetList.size(); i++ )
            if( !strcmp( address, internetList[ i ].address ) )
               return &internetList[ i ];
         break;
      case AddressPhone:
         for( i = 0; i < phoneList.size(); i++ )
            if( !strcmp( address, phoneList[ i ].address ) )
               return &phoneList[ i ];
         break;
      case AddressIpx:
         for( i = 0; i < ipxList.size(); i++ )
            if( !strcmp( address, ipxList[ i ].address ) )
               return &ipxList[ i ];
         break;
   }
   return 0;
}

// Empties the lists and refills them from addrBook.cs: entries are $addrbook::nameN / addressN / favoriteN, read until one with
// an empty name, an empty address or no favorite variable.
//@WRITTEN 0x00538020 reloadAddressBook
void AddressBook::reload()
{
   int i;

   clearLists();
   Console->evaluate( "deleteVariables(\"$addrbook::name*\");", true );
   Console->evaluate( "deleteVariables(\"$addrbook::address*\");", true );
   Console->evaluate( "deleteVariables(\"$addrbook::favorite*\");", true );
   Console->evaluate( "purgeResources();", true );
   Console->evaluate( "exec(\"addrbook.cs\");", false );
   for( i = 0; ; i++ )
   {
      char buffer[ 32 ];
      sprintf( buffer, "$addrbook::name%d", i );
      const char *name = Console->getVariable( buffer );
      sprintf( buffer, "$addrbook::address%d", i );
      const char *address = Console->getVariable( buffer );
      sprintf( buffer, "$addrbook::favorite%d", i );
      bool present = Console->getVariable( buffer ) != 0;
      bool flag = Console->getBoolVariable( buffer, false );
      if( !*name || !*address || !present )
         break;
      addEntry( name, address, flag, true );
   }
}

//@WRITTEN 0x0053814c fwd_saveAddressBook
void AddressBook::save()
{
   save( "addrBook.cs", true );
}

// Writes the entries out as $addrbook:: variables and exports them to the file.  Unflagged entries are skipped when onlyFavorites.
//@WRITTEN 0x0053815c saveAddressBook
void AddressBook::save( const char *fileName, bool onlyFavorites )
{
   char buffer[ 32 ];
   int n;

   Console->evaluate( "deleteVariables(\"$addrbook::name*\");", true );
   Console->evaluate( "deleteVariables(\"$addrbook::address*\");", true );
   Console->evaluate( "deleteVariables(\"$addrbook::favorite*\");", true );
   Console->evaluate( "purgeResources();", true );
   n = 0;
   for( int i = 0; i < internetList.size(); i++ )
   {
      if( !internetList[ i ].flag && onlyFavorites )
         continue;
      sprintf( buffer, "$addrbook::name%d", n );
      Console->setVariable( buffer, internetList[ i ].name ? internetList[ i ].name : "Unkown" );
      sprintf( buffer, "$addrbook::address%d", n );
      Console->setVariable( buffer, internetList[ i ].address );
      sprintf( buffer, "$addrbook::favorite%d", n );
      Console->setBoolVariable( buffer, internetList[ i ].flag );
      n++;
   }
   for( int i = 0; i < phoneList.size(); i++ )
   {
      if( !phoneList[ i ].flag && onlyFavorites )
         continue;
      sprintf( buffer, "$addrbook::name%d", n );
      Console->setVariable( buffer, phoneList[ i ].name ? phoneList[ i ].name : "Unkown" );
      sprintf( buffer, "$addrbook::address%d", n );
      Console->setVariable( buffer, phoneList[ i ].address );
      sprintf( buffer, "$addrbook::favorite%d", n );
      Console->setBoolVariable( buffer, phoneList[ i ].flag );
      n++;
   }
   for( int i = 0; i < ipxList.size(); i++ )
   {
      if( !ipxList[ i ].flag && onlyFavorites )
         continue;
      sprintf( buffer, "$addrbook::name%d", n );
      Console->setVariable( buffer, ipxList[ i ].name ? ipxList[ i ].name : "Unkown" );
      sprintf( buffer, "$addrbook::address%d", n );
      Console->setVariable( buffer, ipxList[ i ].address );
      sprintf( buffer, "$addrbook::favorite%d", n );
      Console->setBoolVariable( buffer, ipxList[ i ].flag );
      n++;
   }
   DeleteFile( fileName );
   Console->evaluatef( "export(\"$addrbook::*\",\"%s\");", fileName );
   SimGame::get()->setDefaultSearchPath( Console->getVariable( "$consoleWorld::defaultSearchPath" ) );
}


//@WRITTEN 0x0053843c SimGui::JoinDelegate::JoinDelegate
JoinDelegate::JoinDelegate()
{
   m_browseMode = AddressNone;
   id = JoinDelegateId;
}

//@WRITTEN 0x00538548 SimGui::JoinDelegate::onAdd
bool JoinDelegate::onAdd()
{
   Net::g_joinDelegateOpen = true;
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   Console->evaluate( "purgeResources();", false );
   Console->evaluate( "loadPlayerPref();", false );
   m_addressBook.reload();
   Console->setBoolVariable( "$Gui::DelayedJoin", false );
   return true;
}

//@WRITTEN 0x005385cc SimGui::JoinDelegate::onRemove
void JoinDelegate::onRemove()
{
   Net::g_joinDelegateOpen = false;
   m_addressBook.save();
   Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false );
   Parent::onRemove();
}

// The connection-type combo: "IP" and "IPX" when the client/server delegate carries those transports, the saved choice
// selected, then the lists for that mode.
//@WRITTEN 0x005385fc SimGui::JoinDelegate::populateConnectionTypeList
void JoinDelegate::populateConnectionTypeList()
{
   char unused[ 256 ];                      // original keeps a 256-byte frame slot here; nothing reads it
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_CBX_CONNECTION_TYPES ) );
   GuiTextList *list = combo->getContentTextList();
   ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
   if( cDel->hasTransportNamed( "IP" ) )
   {
      list->addEntryBack( SimTagDictionary::getString( manager, IDSTR_UDP ) );
      static_cast<GuiComboTextList *>( list )->setLastEntryDataWord( (void *) 0 );
   }
   if( cDel->hasTransportNamed( "IPX" ) )
   {
      list->addEntryBack( SimTagDictionary::getString( manager, IDSTR_IPX ) );
      static_cast<GuiComboTextList *>( list )->setLastEntryDataWord( (void *) 3 );
   }
   Int32 i = list->findEntry( Console->getVariable( "$client::ConnectionType" ) );
   if( i < 0 )
      i = 0;
   list->setSelectedIndex( i );
   combo->updateTextFromListSelection();
   addSelectedServerToAddressBook( false, 4 );
}

// Switches the browse mode (to `mode` when setMode, else to the connection-type combo's choice), folds the lists of the mode left back
// into the address book, and fills the lists of the mode entered; an empty internet or IPX list asks the masters.
//@WRITTEN 0x005386dc SimGui::JoinDelegate::addSelectedServerToAddressBook
void JoinDelegate::addSelectedServerToAddressBook( bool setMode, Int32 mode )
{
   Int32 oldMode = m_browseMode;
   if( setMode )
      m_browseMode = mode;
   else
   {
      GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_CBX_CONNECTION_TYPES ) );
      GuiTextList *list = combo->getContentTextList();
      m_browseMode = AddressNone;
      if( list->getSelectedIndex() < 0 )
         return;
      UInt32 data = (UInt32) static_cast<GuiComboTextList *>( list )->selectedServerRowDataWord();
      switch( data )
      {
         case AddressInternet:
         case AddressPhone:
         case AddressSerial:
         case AddressIpx:
            m_browseMode = data;
      }
   }
   if( oldMode == m_browseMode )
      return;

   Control *content = m_canvas->getContentControl();
   GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
   GuiServerScrollList *serverScroll = dynamic_cast<GuiServerScrollList *>( content->findControlWithTag( IDJNM_FSL_SERVER_SCROLL_LIST ) );
   GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( content->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
   GuiPhoneScrollList *phoneScroll = dynamic_cast<GuiPhoneScrollList *>( content->findControlWithTag( IDJNM_FSL_PHONE_SCROLL_LIST ) );
   if( !serverList )
      return;

   int i;
   switch( oldMode )
   {
      case AddressInternet:
      case AddressIpx:
      {
         Vector<ESCSDelegate::GameInfo *> &recs = serverList->records;
         for( i = 0; i < recs.size(); i++ )
            m_addressBook.addEntry( recs[ i ]->name, recs[ i ]->address, recs[ i ]->favorite, true );
         serverScroll->setVisible( false );
         break;
      }
      case AddressPhone:
         for( i = 0; i < phoneList->pairs.size(); i++ )
            m_addressBook.addEntry( phoneList->pairs[ i ].name, phoneList->pairs[ i ].address, false, true );
         phoneScroll->setVisible( false );
         break;
   }

   switch( m_browseMode )
   {
      case AddressInternet:
         serverList->freeServerListEntries();
         for( i = 0; i < m_addressBook.internetList.size(); i++ )
            serverList->buildServerListEntryRecord( m_addressBook.internetList[ i ].name, m_addressBook.internetList[ i ].address,
                                                    m_addressBook.internetList[ i ].flag );
         serverScroll->setVisible( true );
         if( serverList->records.size() == 0 )
            pollMasterServers();
         break;
      case AddressIpx:
         serverList->freeServerListEntries();
         for( i = 0; i < m_addressBook.ipxList.size(); i++ )
            serverList->buildServerListEntryRecord( m_addressBook.ipxList[ i ].name, m_addressBook.ipxList[ i ].address,
                                                    m_addressBook.ipxList[ i ].flag );
         serverScroll->setVisible( true );
         if( serverList->records.size() == 0 )
            pollMasterServers();
         break;
      case AddressPhone:
         phoneList->freeAddressBookPairs();
         for( i = 0; i < m_addressBook.phoneList.size(); i++ )
            phoneList->replaceStringPairEntry( m_addressBook.phoneList[ i ].name, m_addressBook.phoneList[ i ].address );
         phoneScroll->setVisible( true );
         break;
   }
}

// Enables/disables and shows/hides the screen's buttons for the browse mode and the selection.  In the "none" mode (4) nothing decides
// whether the first button is enabled, so it takes whatever the register held (original bug).
//@WRITTEN 0x005389dc SimGui::JoinDelegate::refreshPhoneList
void JoinDelegate::refreshPhoneList()
{
   Control *content = m_canvas->getContentControl();
   if( content->getTag() != IDSTR_JOIN_GAME )
      return;
   GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
   GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( content->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
#ifdef __clang__
   // clang: 1.004 leaves selected in bl, the low byte of this (both callers: mov eax,ebx; call), when NoAutoCreate is set or m_browseMode is not 0-3
   bool selected = (unsigned char)(unsigned long)this != 0;
#else
   bool selected;
#endif
#line 479
   bool hasRows = false;
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      switch( m_browseMode )
      {
         case AddressInternet:
         case AddressIpx:
            selected = serverList->m_selected >= 0;
            hasRows = serverList->m_rows > 0;
            break;
         case AddressPhone:
            selected = phoneList->m_selected >= 0;
            hasRows = phoneList->m_rows > 0;
            break;
         case AddressSerial:
            selected = true;
            break;
      }
   }
   bool servers;
   ActiveCtrl *button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_JOIN ) );
   button->active = selected;
   button->setUpdate();
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_ADD ) );
   button->setVisible( m_browseMode != AddressSerial );
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_EDIT ) );
   button->setVisible( m_browseMode == AddressPhone );
   button->active = selected;
   button->setUpdate();
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_DELETE ) );
   button->setVisible( m_browseMode != AddressSerial );
   button->active = selected;
   button->setUpdate();
   servers = m_browseMode == AddressIpx || m_browseMode == AddressInternet;
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_MORE_INFO ) );
   button->setVisible( servers );
   button->active = selected;
   button->setUpdate();
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_REFRESH_ALL ) );
   button->setVisible( servers );
   button->active = hasRows;
   button->setUpdate();
   button = static_cast<ActiveCtrl *>( content->findControlWithTag( IDJNM_BTN_FIND_NEW_SERVERS ) );
   button->setVisible( servers );
   button->setUpdate();
}


//@WRITTEN 0x00538c20 SimGui::JoinDelegate::pollMasterServers
void JoinDelegate::pollMasterServers()
{
   Net::timedoutList.clear();
   ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
   int i;
   if( m_browseMode == AddressInternet )
   {
      // stable build: the whole $Inet::Master1..127 array is polled (memstar 8099260 "Query the entire master
      // server array", ExeFixes.cpp:18-66: the loop counter runs to 0x7F and no longer breaks at the first address). Retail
      // polled the first non-empty one of 1..3 only, so a dead first master meant an empty list.
      for( i = 1; i < 128; i++ )
#line 536
      {
         char master[256];
         sprintf( master, "$Inet::Master%d", i );
         const char *addr = Console->getVariable( master );
         if( addr && *addr )
         {
            Console->printf( "Polling master server %d [%s]", i, addr );
            cDel->pushPingInfoRequest( addr, 0 );
#line 545
         }
      }
      i = 1;
      while( 1 )
      {
         char broadcast[256];
         sprintf( broadcast, "$inet::IPBroadcast%d", i );
         const char *addr = Console->getVariable( broadcast );
         if( !addr || !*addr )
            return;
         cDel->pushPingInfoRequest( addr, 0 );
         i++;
      }
   }
   if( m_browseMode == AddressIpx )
   {
      i = 1;
      while( 1 )
      {
         char ipx[256];
         sprintf( ipx, "$inet::IPXBroadcast%d", i );
         const char *addr = Console->getVariable( ipx );
         if( !addr || !*addr )
            return;
         cDel->pushPingInfoRequest( addr, 0 );
         i++;
      }
   }
}


static bool  gJoinBlink = false;
static float gJoinBlinkTime = 0.0f;

// Every frame: a delayed join starts the join prompt; the status line blinks between two fonts every 0.15 s and, in the
// two server modes, shows how many ping/game requests are outstanding; a server row that was pinged is marked for redraw.
//@WRITTEN 0x00538d40 SimGui::JoinDelegate::preRender
void JoinDelegate::preRender()
{
   char text[ 256 ];
   if( Console->getBoolVariable( "$Gui::DelayedJoin", false ) )
   {
      Console->setBoolVariable( "$Gui::DelayedJoin", false );
      handleJoinServerPrompt();
      return;
   }
   if( manager->getCurrentTime() - gJoinBlinkTime > 0.15f )
   {
      gJoinBlink = !gJoinBlink;
      gJoinBlinkTime = manager->getCurrentTime();
   }
   Control *content = m_canvas->getContentControl();
   SimpleText *status = dynamic_cast<SimpleText *>( content->findControlWithTag( IDSTR_JNM_NUM_BEING_QUERIED ) );
   if( !status )
      return;
   status->setFont( gJoinBlink ? IDFNT_FONTIS_10_4 : IDFNT_FONTIS_10_3 );
   if( m_browseMode != AddressInternet && m_browseMode != AddressIpx )
      status->setText( "" );
   else
   {
      ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
      int pending = cDel->pingList.size() + cDel->gameList.size();
      if( pending == 0 )
      {
         status->setText( "" );
         GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
         if( serverList )
         {
            for( int i = 0; i < serverList->records.size(); i++ )
            {
               if( serverList->records[ i ]->pinged )
               {
                  serverList->records[ i ]->pinged = false;
                  serverList->records[ i ]->pingTimedOut = true;
                  serverList->setUpdate();
               }
            }
         }
      }
      else
      {
         sprintf( text, SimTagDictionary::getString( manager, IDSTR_JNM_NUM_BEING_QUERIED ), pending );
         status->setText( text );
      }
   }
   status->setUpdate();
}

//@WRITTEN 0x00538f14 SimGui::JoinDelegate::refreshServerList
void JoinDelegate::refreshServerList()
{
   ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
   Control *content = m_canvas->getContentControl();
   GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
   for( int i = 0; i < serverList->records.size(); i++ )
   {
      cDel->pushPingInfoRequest( serverList->records[ i ]->address, 0 );
      serverList->records[ i ]->pinged = true;
      serverList->setUpdate();
   }
}

// Puts the selected row's connect string in $client::ConnectTo.  A phone-book row (modes 1, 2) is turned into a modem/COM string through
// the combo's choice; a server row (modes 0, 3) is checked first: no information yet raises the error dialog and answers false, a closed
// server or a passworded one sets the prompt flags.
//@WRITTEN 0x00538fa0 SimGui::JoinDelegate::setClientConnectToFromSelection
bool JoinDelegate::setClientConnectToFromSelection()
{
   int number;
   char port[ 8 ];
   char error[ 256 ];
   Control *content = m_canvas->getContentControl();
   switch( m_browseMode )
   {
      case AddressPhone:
      case AddressSerial:
      {
         GuiTextList *list = static_cast<GuiComboBox *>( content->findControlWithTag( IDJNM_CBX_CONNECTION_TYPES ) )->getContentTextList();
         number = 1;
         if( m_browseMode == AddressPhone )
         {
            int scanned = sscanf( list->getSelectedText(), "%s %d", port, &number );
            m_serverClosed = true;
            GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( content->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
            Int32 sel = phoneList->m_selected;
            Console->evaluatef( "$client::ConnectTo = \"MODEM%d:%s\";", number, &phoneList->pairs[ sel ].address[ 6 ] );
         }
         else
         {
            sscanf( list->getSelectedText(), SimTagDictionary::getString( manager, IDSTR_SERIAL ), &number );
            Console->evaluatef( "$client::ConnectTo = \"COM%d:\";", number );
         }
         break;
      }
      case AddressInternet:
      case AddressIpx:
      {
         GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
         Int32 sel = serverList->m_selected;
         if( !serverList->records[ sel ]->hasInfo )
         {
            sprintf( error, SimTagDictionary::getString( manager, IDSTR_DIFFERENT_VERSION ), serverList->records[ sel ]->hostName, ssGameVersion );
            Console->setVariable( "Dlg::Error", error );
            m_canvas->onMessage( 0, IDDLG_ERROR );
            return false;
         }
         if( !serverList->records[ sel ]->responded )
            m_serverClosed = true;
         else if( serverList->records[ sel ]->isPassworded() )
            m_passwordRequired = true;
         Console->setVariable( "$client::ConnectTo", serverList->records[ sel ]->address );
         break;
      }
   }
   return true;
}

//@WRITTEN 0x005391b8 SimGui::JoinDelegate::handleJoinServerPrompt
void JoinDelegate::handleJoinServerPrompt()
{
   saveSelectedConnectionType();
   if( m_passwordRequired )
   {
      m_promptShown = true;
      Console->setVariable( "$Dlg::Password", SimTagDictionary::getString( manager, IDSTR_PASSWORD_REQUIRED ) );
      m_canvas->onMessage( 0, IDDLG_PASSWORD );
      return;
   }
   if( m_serverClosed )
   {
      m_promptShown = true;
      Console->setVariable( "$Dlg::Password", SimTagDictionary::getString( manager, IDSTR_PASSWORD_PROMPT ) );
      m_canvas->onMessage( 0, IDDLG_PASSWORD );
      return;
   }
   addSelectedServerToAddressBook( true, AddressNone );
   Console->evaluate( "joinServer($client::ConnectTo, \"\", \"Join.gui\");" );
}

// Deletes the selected row from the list on show and from the address book (internet and IPX lists, then the phone book).
//@WRITTEN 0x00539270 SimGui::JoinDelegate::deleteSelectedEntry
void JoinDelegate::deleteSelectedEntry()
{
   switch( m_browseMode )
   {
      case AddressInternet:
      case AddressIpx:
      {
         GuiServerList *serverList = dynamic_cast<GuiServerList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
         Int32 sel = serverList->m_selected;
         if( sel >= 0 )
         {
            m_addressBook.removeEntryByAddress( serverList->records[ sel ]->address );
            serverList->removeServerListEntryByName( serverList->records[ sel ]->address );
            serverList->setUpdate();
         }
         break;
      }
      case AddressPhone:
      {
         GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
         Int32 sel = phoneList->m_selected;
         if( sel >= 0 )
         {
            m_addressBook.removeEntryByAddress( phoneList->pairs[ sel ].address );
            phoneList->removeStringPairEntry( phoneList->pairs[ sel ].address );
         }
         break;
      }
      case AddressSerial:
      case AddressNone:
         break;
   }
}


// Copies the selected row into m_selected and publishes it to the script variables the info panel shows ($GameInfo::HostName, ::Version,
// and the three limits while the row has information), then asks the canvas to show the panel.
//@WRITTEN 0x0053937c SimGui::JoinDelegate::updateGameInfoFromSelection
void JoinDelegate::updateGameInfoFromSelection()
{
   char text[ 100 ];
   char digits[ 52 ];
   GuiServerList *serverList = dynamic_cast<GuiServerList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
   if( serverList )
   {
      m_selected = *serverList->records[ serverList->m_selected ];
      Console->setVariable( "GameInfo::HostName", m_selected.name );
      strcpy( text, m_selected.hostName );
      sprintf( digits, "%02d", ( m_selected.serverFlags >> 24 ) & 0xff );
      text[ 7 ] = digits[ 0 ];
      text[ 8 ] = digits[ 1 ];
      text[ 10 ] = 0;
      Console->setVariable( "GameInfo::Version", text );
      if( m_selected.hasInfo && m_selected.responded )
      {
         Console->setIntVariable( "GameInfo::SpawnLimit", m_selected.spawnLimit );
         Console->setIntVariable( "GameInfo::FragLimit", m_selected.fragLimit );
         Console->setIntVariable( "GameInfo::TimeLimit", m_selected.timeLimit );
      }
      else
      {
         Console->setVariable( "GameInfo::SpawnLimit", "" );
         Console->setVariable( "GameInfo::FragLimit", "" );
         Console->setVariable( "GameInfo::TimeLimit", "" );
      }
      m_canvas->onMessage( this, IDDLG_GAME_INFO );
   }
}

//@WRITTEN 0x0053963c SimGui::JoinDelegate::addServerToAddressBook
void JoinDelegate::addServerToAddressBook( ESCSDelegate::GameInfo *rec )
{
   Control *content = m_canvas->getContentControl();
   if( content->getTag() == IDSTR_JOIN_GAME )
   {
      if( m_addressBook.addEntry( rec->name, rec->address, false, false ) )
      {
         if( classifyAddressTransport( rec->address ) == m_browseMode )
         {
            GuiServerList *serverList = dynamic_cast<GuiServerList *>( content->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
            switch( m_browseMode )
            {
               case AddressInternet:
               case AddressIpx:
                  serverList->addServerRecord( rec );
                  break;
            }
         }
      }
   }
}


// A new screen became the content: any other screen than the Join screen just folds the lists back; the Join screen starts
// the shell music, sets the browse mode to "none", builds its two scroll wrappers into the holder unless $Gui::NoAutoCreate,
// fills the connection-type combo and the button states.
//@WRITTEN 0x005396cc SimGui::JoinDelegate::onNewContentControl
void JoinDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   if( !newGui )
      return;
   startShellMusic();
   if( newGui->getTag() != IDSTR_JOIN_GAME )
   {
      addSelectedServerToAddressBook( true, AddressNone );
      return;
   }
   m_browseMode = AddressNone;
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      Control *holder = m_canvas->getContentControl()->findControlWithTag( IDSTR_SEARCHING );
      GuiServerScrollList *serverScroll = new GuiServerScrollList;
      serverScroll->position.set( 7, 0x32 );
      serverScroll->extent.set( 0x210, 0x111 );
      manager->addObject( serverScroll );
      holder->addObject( serverScroll );
      serverScroll->onWake();
      serverScroll->setVisible( false );
      GuiPhoneScrollList *phoneScroll = new GuiPhoneScrollList;
      phoneScroll->position.set( 7, 0x32 );
      phoneScroll->extent.set( 0x210, 0x111 );
      manager->addObject( phoneScroll );
      holder->addObject( phoneScroll );
      phoneScroll->onWake();
      phoneScroll->setVisible( false );
   }
   populateConnectionTypeList();
   refreshPhoneList();
   m_canvas->rebuildTabList();
}

// The Join screen's button messages.  Only the screen itself is handled here;
// everything else, and every message that falls out of the switch, goes on to Responder::onMessage after the buttons are refreshed.
//   type changed   0x230f6  join              0x230f7  add (new phone entry)   0x230f8  delete
//   0x230fa  server info       0x230fc  refresh                 0x230fd  poll the masters
//   connection-type combo's own message
//@WRITTEN 0x0053985c SimGui::JoinDelegate::onMessage
DWORD JoinDelegate::onMessage( SimObject *sender, DWORD msg )
{
   SimObject **senderSlot = &sender;           // the original function keeps the sender in its stack slot, not a register
   if( m_canvas->getContentControl()->getTag() != IDSTR_JOIN_GAME )
      return Parent::onMessage( sender, msg );

   switch( msg )
   {
      case IDJNM_CBX_CONNECTION_TYPES:
         addSelectedServerToAddressBook( false, 4 );
         break;
      case IDJNM_BTN_REFRESH_ALL:
         refreshServerList();
         break;
      case IDJNM_BTN_FIND_NEW_SERVERS:
         pollMasterServers();
         break;
      case IDJNM_BTN_DELETE:
         deleteSelectedEntry();
         break;
      case IDJNM_BTN_JOIN:
         m_passwordRequired = false;
         m_serverClosed = false;
         if( setClientConnectToFromSelection() )
         {
            IRCClient *irc = IRCClient::find( manager );
            if( !Console->getBoolVariable( "$IRC::OnInSim", false ) )
               irc->disconnect();
            else
            {
               ESCSDelegate::GameInfo rec;
               GuiServerList *serverList = dynamic_cast<GuiServerList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
               if( serverList->m_selected >= 0 && serverList->m_rows >= 0
                   && strnicmp( Console->getVariable( "$Client::ConnectTo" ), "IP:", 3 ) == 0 )
               {
                  rec = *serverList->records[ serverList->m_selected ];
                  irc->onJoinServer( rec.missionName && *rec.missionName ? rec.missionName : "Starsiege", rec.name,
                                     Console->getVariable( "$Client::ConnectTo" ), !rec.responded, rec.isPassworded() );
               }
            }
            if( Console->getBoolVariable( "$Pref::PromptToRecord", false ) )
               m_canvas->onMessage( this, IDDLG_MP_RECORD );
            else
               handleJoinServerPrompt();
         }
         break;
      case IDJNM_BTN_MORE_INFO:
         updateGameInfoFromSelection();
         break;
      case IDJNM_BTN_ADD:
         m_editEntry = 0;
         m_canvas->onMessage( this, IDDLG_ADDR_EDIT );
         return msg;
      case IDJNM_BTN_EDIT:
         m_editEntry = 1;
         m_canvas->onMessage( this, IDDLG_ADDR_EDIT );
         return msg;
      case IDGUI_MAIN_MENU:
         saveSelectedConnectionType();
         addSelectedServerToAddressBook( true, AddressNone );
         break;
   }
   refreshPhoneList();
   return Parent::onMessage( sender, msg );
}


//@WRITTEN 0x00539d44 SimGui::JoinDelegate::saveSelectedConnectionType
void JoinDelegate::saveSelectedConnectionType()
{
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_CBX_CONNECTION_TYPES ) );
   GuiTextList *list = combo->getContentTextList();
   Console->setVariable( "$client::ConnectionType", list->getSelectedText() );
}

// The phone-book dialog gets its scroll list built into its holder; the address dialog
// is set up for the browse mode.
//@WRITTEN 0x00539d7c SimGui::JoinDelegate::onDialogPush
void JoinDelegate::onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message )
{
   if( dialogGui->getTag() == IDSTR_GAME_INFO )
   {
      Control *holder = dialogGui->findControlWithTag( IDJNM_MORE_INFO_TITLE_WIN );
      GuiPlayerScrollList *scroll = new GuiPlayerScrollList;
      scroll->position.set( 0x14, 0x7e );
      scroll->extent.set( 0x1b0, 0x9b );
      manager->addObject( scroll );
      holder->addObject( scroll );
   }
   if( dialogGui->getTag() == IDDLG_ADDR_EDIT )
      setAddressDialogMode( dialogGui );
}


// Sets up the address dialog for the mode being edited: its title, which of the two port fields show (internet and IPX),
// the field labels, and, when an existing phone-book row is being edited, that row's name and number.
//@WRITTEN 0x00539e38 SimGui::JoinDelegate::setAddressDialogMode
void JoinDelegate::setAddressDialogMode( Control *dialog )
{
   SimpleText *title = static_cast<SimpleText *>( dialog->findControlWithTag( IDSTR_EDIT ) );
   title->setText( SimTagDictionary::getString( manager, m_editEntry == 0 ? IDSTR_NEW_ADDRESS : IDSTR_EDIT_ADDRESS ) );
   dialog->findControlWithTag( IDABK_EDIT_PORT )->setVisible( m_browseMode == AddressInternet || m_browseMode == AddressIpx );
   SimpleText *text = static_cast<SimpleText *>( dialog->findControlWithTag( IDABK_LBL_ADDRESS ) );
   switch( m_browseMode )
   {
      case AddressInternet:
         text->setText( SimTagDictionary::getString( manager, IDSTR_LBL_IP ) );
         break;
      case AddressIpx:
         text->setText( SimTagDictionary::getString( manager, IDSTR_LBL_IPX ) );
         break;
      case AddressPhone:
         text->setText( SimTagDictionary::getString( manager, IDSTR_LBL_NUMBER ) );
         break;
   }
   text = static_cast<SimpleText *>( dialog->findControlWithTag( IDABK_LBL_PORT ) );
   text->setVisible( m_browseMode == AddressInternet || m_browseMode == AddressIpx );
   m_canvas->rebuildTabList();
   if( m_editEntry )
   {
      GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
      SimpleText *nameEdit = static_cast<SimpleText *>( dialog->findControlWithTag( IDABK_EDIT_LABEL ) );
      SimpleText *numberEdit = static_cast<SimpleText *>( dialog->findControlWithTag( IDABK_EDIT_ADDRESS ) );
      nameEdit->setText( phoneList->pairs[ phoneList->m_selected ].name );
      numberEdit->setText( phoneList->pairs[ phoneList->m_selected ].address + 6 );
   }
}


// OK on the address dialog: builds the connect address from its three fields (name, host/number, port) for the browse mode, adds it to the
// list on show (an edited phone row first drops the old one), keeps it in the address book, and for a server row asks for a ping.
//@WRITTEN 0x00539fdc SimGui::JoinDelegate::buildConnectAddressFromDialog
void JoinDelegate::buildConnectAddressFromDialog( Control *dialog )
{
   const char *oldAddress;
   char name[ 256 ];
   char host[ 256 ];
   char port[ 256 ];
   char address[ 256 ];
   bool added = false;
   static_cast<TextEdit *>( dialog->findControlWithTag( IDABK_EDIT_LABEL ) )->getText( name );
   static_cast<TextEdit *>( dialog->findControlWithTag( IDABK_EDIT_ADDRESS ) )->getText( host );
   static_cast<TextEdit *>( dialog->findControlWithTag( IDABK_EDIT_PORT ) )->getText( port );
   GuiServerList *serverList = dynamic_cast<GuiServerList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_SERVER_LIST ) );
   GuiPhoneList *phoneList = dynamic_cast<GuiPhoneList *>( m_canvas->getContentControl()->findControlWithTag( IDJNM_FLT_PHONE_LIST ) );
   switch( m_browseMode )
   {
      case AddressInternet:
         sprintf( address, "IP:%s:%s", host, port );
         serverList->buildServerListEntryRecord( name, address, true );
         added = true;
         break;
      case AddressIpx:
         sprintf( address, "IPX:%s:%s", host, port );
         serverList->buildServerListEntryRecord( name, address, true );
         added = true;
         break;
      case AddressPhone:
         sprintf( address, "MODEM:%s", host );
         if( m_editEntry == 1 )
         {
            oldAddress = phoneList->pairs[ phoneList->m_selected ].address;
            m_addressBook.removeEntryByAddress( oldAddress );
            phoneList->removeStringPairEntry( oldAddress );
         }
         phoneList->replaceStringPairEntry( name, address );
         phoneList->setControlStringCopy( address );
         break;
   }
   m_addressBook.addEntry( name, address, true, true );
   if( added )
   {
      ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
      for( int i = 0; i < serverList->records.size(); i++ )
      {
         if( strcmp( serverList->records[ i ]->address, address ) == 0 )
         {
            cDel->pushPingInfoRequest( serverList->records[ i ]->address, 0 );
            serverList->records[ i ]->pinged = true;
            break;
         }
      }
   }
}

// The destructor is the compiler's own: the original one has no vtable-pointer stores before its member destructors, which
// an explicit ~JoinDelegate() adds.
//@WRITTEN 0x005309bc SimGui::JoinDelegate::~JoinDelegate

// The dialogs the screen pushes: the address dialog builds a list entry on OK, 0x1adc6 flags a delayed join, and the password
// prompt joins with what was typed.
//@WRITTEN 0x0053a23c SimGui::JoinDelegate::onDialogPop
Int32 JoinDelegate::onDialogPop( Control *dialog, Int32 message )
{
   char text[ 256 ];
   switch( dialog->getTag() )
   {
      case IDSTR_PASSWORD:
         if( m_promptShown )
         {
            m_promptShown = false;
            if( message == IDDLG_OK )
            {
               TextEdit *edit = static_cast<TextEdit *>( dialog->findControlWithTag( IDEDT_DLG_TEXT ) );
               text[ 0 ] = 0;
               edit->getText( text );
               addSelectedServerToAddressBook( true, AddressNone );
               Console->evaluatef( "joinServer($client::ConnectTo, \"%s\", \"Join.gui\");", text );
               return 0;
            }
         }
         break;
      case IDDLG_ADDR_EDIT:
         if( message == IDDLG_OK )
            buildConnectAddressFromDialog( dialog );
         break;
      case IDDLG_MP_RECORD:
         Console->setBoolVariable( "$Gui::DelayedJoin", true );
         break;
   }
   return 0;
}

} // namespace SimGui

// JoinDelegate is registered under the name "SimGui::JoinDelegate", tag 'DGjo', from outside the
// namespace, as ssWaitRoomDelegate.cpp explains.
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

