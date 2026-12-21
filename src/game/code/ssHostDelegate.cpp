#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "simGuiDelegate.h"
#include <grdFile.h>                // the .sae/.dtb/.dtf default-argument literals start the pool
#include "ssShellControls.h"
#include "guiButton.h"
#include "simGuiBitmapCtrl.h"
#include "guiTabCtrl.h"
#include "ESCSDelegate.h"
#include "ircClient.h"
#include "simGuiTextEdit.h"
#include "ssTeamRelation.h"
#include "datPlugin.h"
#include "ssVehicleDefClasses.h"
#include "simGame.h"
#include "hostDelegate.h"
#if STARSIEGE_VERSION >= 1004
extern bool gDatScriptsLoading;   // ssDatPlugin.cpp
#endif

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
extern const char *maskToTagString( UInt8 mask, SimManager * );
extern void forceRenderSingleFrame();

namespace SimGui
{

// The row the three sorted option lists collect: the definition's key and its displayed name.  qsort's comparator
// copies both rows to the stack.
struct SSHostListRow
{
   Int32       key;
   const char *name;
};


class HostToggle : public SimpleText
{
public:
   UInt8 gap[ 0x2f0 - sizeof( SimpleText ) ];
   bool state;
};


// m_qsort's comparator for the sorted option lists: names compared without case, a row with no name sorts first.  qsort
// hands it pointers to rows; both rows are copied to the stack.
//@WRITTEN 0x00533434 SimGui::HostDelegate::compareListRows
static int __cdecl compareListRows( const void *a, const void *b )
{
   SSHostListRow ra = *(const SSHostListRow *) a;
   SSHostListRow rb = *(const SSHostListRow *) b;
   if( ra.name && rb.name )
      return stricmp( ra.name, rb.name );
   if( !ra.name && !rb.name )
      return 0;
   if( !ra.name )
      return -1;
   return 1;
}

//@WRITTEN 0x00533498 SimGui::HostDelegate::HostDelegate
HostDelegate::HostDelegate()
{
}

// The message of the first of the five tab pages (host.gui) that exists and is visible; none visible yields the first page's.
// Nothing in the image calls it.  The page tags are, the messages.
//@WRITTEN 0x005334c8 SimGui::HostDelegate::firstVisibleControlMessage
DWORD HostDelegate::firstVisibleControlMessage()
{
   static const DWORD pages[ 5 ] = { IDHMP_BASIC, IDHMP_ADVANCED, IDHMP_VEHICLE, IDHMP_WEAPON, IDHMP_COMPONENT };
   static const DWORD messages[ 5 ] = { IDHMT_BASIC, IDHMT_ADVANCED, IDHMT_VEHICLE, IDHMT_WEAPON, IDHMT_COMPONENT };
   Control *content = m_canvas->getContentControl();
   for( Int32 i = 0; i < 5; i++ )
   {
      Control *page = content->findControlWithTag( pages[ i ] );
      if( page && page->isVisible() )
         return messages[ i ];
   }
   return messages[ 0 ];
}

// Shows the one tab page `tag` and hides the other four.
//@WRITTEN 0x00533524 SimGui::HostDelegate::selectExclusiveTabByTag
void HostDelegate::selectExclusiveTabByTag( DWORD tag )
{
   static const Int32 gHostTabPageTags[ 5 ] = { IDHMP_BASIC, IDHMP_ADVANCED, IDHMP_VEHICLE, IDHMP_WEAPON, IDHMP_COMPONENT };
   Control *content = m_canvas->getContentControl();
   for( Int32 i = 0; i < 5; i++ )
   {
      Control *page = content->findControlWithTag( gHostTabPageTags[ i ] );
      if( page )
         page->setVisible( tag == gHostTabPageTags[ i ] );
   }
   content->setUpdate();
}

// Gives the first responder to the tab control carrying `tag`; an active one is activated first.
//@WRITTEN 0x00533574 SimGui::HostDelegate::focusControlByTagIfEnabled
void HostDelegate::focusControlByTagIfEnabled( DWORD tag )
{
   Control *content = m_canvas->getContentControl();
   GuiTabCtrl *ctrl = dynamic_cast<GuiTabCtrl *>( content->findControlWithTag( tag ) );
   if( ctrl )
   {
      if( ctrl->active )
         ctrl->onAction();
      m_canvas->makeFirstResponder( ctrl );
   }
}

// Copies every control of the host screen into the $server:: variables the server reads, after clearing them; the transport and team switches
// follow.
//@WRITTEN 0x005335dc SimGui::HostDelegate::saveServerGameRules
void HostDelegate::saveServerGameRules()
{
   char text[ 256 ];
   Control *content = m_canvas->getContentControl();
   Console->evaluate( "deleteVariables(\"$server::*\");" );
   const char *mission = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_SCENARIO ) )->getContentTextList()->getSelectedText();
   Console->setVariable( "$server::Mission", mission ? mission : "" );
   const char *type = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_GAME_TYPE ) )->getContentTextList()->getSelectedText();
   bool teamGame = type && strcmp( type, SimTagDictionary::getString( manager, IDSTR_TEAM_PLAY ) ) == 0;
   Console->setBoolVariable( "$server::TeamPlay", teamGame );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_SERVER_NAME ) )->getText( text );
   Console->setVariable( "$server::HostName", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_UDP_PORT_NUMBER ) )->getText( text );
   Console->setIntVariable( "$server::UDPPortNumber", atol( text ) );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_IPX_PORT ) )->getText( text );
   Console->setIntVariable( "$server::IPXPortNumber", atol( text ) );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_NUM_PLAYERS_ALLOW ) )->getText( text );
   Console->setIntVariable( "$server::MaxPlayers", atol( text ) );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_FRAG_LIMIT ) )->getText( text );
   Console->setVariable( "$server::FragLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_TIME_LIMIT ) )->getText( text );
   Console->setVariable( "$server::TimeLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_SPAWN_LIMIT ) )->getText( text );
   Console->setVariable( "$server::SpawnLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_PASSWORD ) )->getText( text );
   Console->setVariable( "$server::Password", text );
   Console->setBoolVariable( "$server::DropInProgress", static_cast<HostToggle *>( content->findControlWithTag( IDSTR_DROP_IN_PROGRESS ) )->state );
   Console->setBoolVariable( "$server::AllowMixedTech", static_cast<HostToggle *>( content->findControlWithTag( IDSTR_ALLOW_MIXED_TECH ) )->state );
   Console->setBoolVariable( "$server::FactoryVehOnly", static_cast<HostToggle *>( content->findControlWithTag( IDSTR_FACTORY_VEH_ONLY ) )->state );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_OPT_TECH_LEVEL_LIM ) )->getText( text );
   Console->setVariable( "$server::TechLevelLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_OPT_COMBAT_VALUE_LIM ) )->getText( text );
   Console->setVariable( "$server::CombatValueLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDSTR_OPT_MASS_LIM ) )->getText( text );
   Console->setVariable( "$server::MassLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE ) )->getText( text );
   Console->setVariable( "$server::TeamCombatValueLimit", text );
   static_cast<TextEdit *>( content->findControlWithTag( IDEDT_TEAM_MASS ) )->getText( text );
   Console->setVariable( "$server::TeamMassLimit", text );
   setTransportActivation();
   saveTeamAllowSettings();
}

// The inverse of loadTeamAllowSettings: each team check box (an active, checked one) goes back into its $server::AllowTeam* switch.
//@WRITTEN 0x00533904 SimGui::HostDelegate::saveTeamAllowSettings
void HostDelegate::saveTeamAllowSettings()
{
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return;
   Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
   for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         switch( button->m_chatEntryClientId )
         {
            case TeamMaskRed:
               Console->setBoolVariable( "$server::AllowTeamRed", button->active && button->m_checked );
               break;
            case TeamMaskYellow:
               Console->setBoolVariable( "$server::AllowTeamYellow", button->active && button->m_checked );
               break;
            case TeamMaskBlue:
               Console->setBoolVariable( "$server::AllowTeamBlue", button->active && button->m_checked );
               break;
            case TeamMaskPurple:
               Console->setBoolVariable( "$server::AllowTeamPurple", button->active && button->m_checked );
               break;
         }
      }
   }
}

// Stores the transport the connection combo names in the $server::UDPActivate / $server::IPXActivate switches: "IP" the first,
// "IPX" the second, anything else (the both entry) both.
//@WRITTEN 0x00533a5c SimGui::HostDelegate::setTransportActivation
void HostDelegate::setTransportActivation()
{
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) );
   GuiTextList *list = combo->getContentTextList();
   const char *transport = list->getSelectedText();
   Console->setBoolVariable( "$server::UDPActivate", false );
   Console->setBoolVariable( "$server::IPXActivate", false );
   if( stricmp( transport, SimTagDictionary::getString( IDSTR_UDP ) ) == 0 )
      Console->setBoolVariable( "$server::UDPActivate", true );
   else if( stricmp( transport, SimTagDictionary::getString( IDSTR_IPX ) ) == 0 )
      Console->setBoolVariable( "$server::IPXActivate", true );
   else
   {
      Console->setBoolVariable( "$server::UDPActivate", true );
      Console->setBoolVariable( "$server::IPXActivate", true );
   }
}

//@WRITTEN 0x00533b1c SimGui::HostDelegate::setupWaitRoomCallbacks
void HostDelegate::setupWaitRoomCallbacks()
{
   char buf[ 256 ];
   Console->evaluate( "guiLoad(\"Loading.gui\");" );
   forceRenderSingleFrame();
   Console->setBoolVariable( "$Gui::ServerCreated", false );
   Console->setVariable( "$Gui::OnErrScreen", "GuiLoadContentCtrl(simCanvas,\"Host.gui\");" );
   Console->setIntVariable( "$Gui::OnExitWaitRoom", IDGUI_MAIN_MENU );
   Console->evaluate( "newServer();", false );
   Console->evaluate( "focusServer();", false );
   Console->evaluate( "initializeServer();", false );
   SimManager *server = SimGame::get()->getManager( SimGame::SERVER );
   Console->evaluate( "newObject( serverDelegate, ESCSDelegate, true, \"LOOPBACK\", 0);", false );
   Console->evaluate( "newObject( \"\", ChatDispatcher);", false );
   ESCSDelegate *sDel = dynamic_cast<ESCSDelegate *>( server->findObject( "serverDelegate" ) );
   Console->evaluate( "deleteVariables(\"$Gui::TransportActivateErr*\");" );
   Int32 errors = 0;
   if( Console->getBoolVariable( "$server::UDPActivate", false ) )
   {
      if( !sDel->activateUDP( Console->getIntVariable( "$server::UDPPortNumber", 0 ) ) )
      {
         sprintf( buf, "$Gui::TransportActivateErr%d", errors++ );
         Console->setVariable( buf, SimTagDictionary::getString( IDSTR_ACTIVATE_UDP_FAILED ) );
      }
   }
   if( Console->getBoolVariable( "$server::IPXActivate", false ) )
   {
      if( !sDel->activateIPX( Console->getIntVariable( "$server::IPXPortNumber", 0 ) ) )
      {
         sprintf( buf, "$Gui::TransportActivateErr%d", errors++ );
         Console->setVariable( buf, SimTagDictionary::getString( IDSTR_ACTIVATE_IPX_FAILED ) );
      }
   }
   Console->evaluate( "loadMission( $server::Mission );" );
   Console->evaluate( "focusClient();", false );
   Console->setVariable( "$Gui::OnGameExit", "deleteServer();" );
   Console->setBoolVariable( "$Gui::ServerCreated", true );
   Console->setIntVariable( "$client::team", 4 );
   Console->setVariable( "$client::Password", Console->getVariable( "$server::Password" ) );
   Console->setIntVariable( "$Gui::WaitRoomCancelText", IDSTR_KILL_SERVER );
   Console->evaluate( "connect(LOOPBACK);" );
}

// The mission combo: emptied, then one entry per Multiplayer\*.mis (the extension cut off), sorted, the first selected.
//@WRITTEN 0x00533dc0 SimGui::HostDelegate::populateMissionList
void HostDelegate::populateMissionList()
{
   WIN32_FIND_DATAA fd;
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) );
   GuiTextList *list = combo->getContentTextList();
   combo->setText( "" );
   HANDLE h = FindFirstFileA( "Multiplayer\\*.mis", &fd );
   if( h != INVALID_HANDLE_VALUE )
   {
      do
      {
         *strrchr( fd.cFileName, '.' ) = 0;
         list->addEntryBack( fd.cFileName );
      } while( FindNextFileA( h, &fd ) );
      FindClose( h );
   }
   list->sortListEntries();
   list->setSelectedIndex( 0 );
   combo->updateTextFromListSelection();
   updateMissionPreview();
}

//@WRITTEN 0x00533e64 SimGui::HostDelegate::clearMissionCyclingVars
void HostDelegate::clearMissionCyclingVars()
{
   Console->evaluate( "deleteVariables(\"$MissionCycling::*\");" );
}

// The vehicle list: one check-box button per pilotable, unrestricted, non-flyer chassis, named by its display tag, sorted
// by name.  Each chassis' permission byte is set as the button is made.
//@WRITTEN 0x00533e7c SimGui::HostDelegate::populateVehicleList
void HostDelegate::populateVehicleList()
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;
   GuiActiveArray *array = static_cast<GuiActiveArray *>( m_canvas->getContentControl()->findControlWithTag( IDSAA_VEHICLE_LIST ) );
   array->setColumns( 1 );
   Point2I spacing( 5, 5 );
   array->spacing = spacing;
   Point2I cellSize( 0x13c, 0x14 );
   array->cellSize = cellSize;
   VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
   Vector<SSHostListRow> rows( 5 );
   Int32 i;
   for( i = 0; i < defs->size(); i++ )
   {
      if( (*defs)[ i ]->family != 2 && (*defs)[ i ]->pilotable0D && !(*defs)[ i ]->restricted )
      {
         SSHostListRow row;
         row.key = (*defs)[ i ]->definitionId;
         row.name = SimTagDictionary::getString( manager, (*defs)[ i ]->displayNameTag );
         rows.push_back( row );
         (*defs)[ i ]->allowed = 1;
      }
   }
   m_qsort( rows.address(), rows.size(), sizeof( SSHostListRow ), compareListRows );
   for( i = 0; i < rows.size(); i++ )
   {
      GuiButton *button = new GuiButton;
      manager->addObject( button );
      array->addObject( button );
      button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX_ALT );
      button->setText( rows[ i ].name );
      button->m_chatEntryClientId = rows[ i ].key;
      button->message = IDSAA_VEHICLE_LIST;
      button->extent.x = 0x13b;
      button->m_checked = true;
      button->setUpdate();
   }
}

// The weapon-type list, as populateVehicleList over the weapon types numbered 100 and up.
//@WRITTEN 0x005340b0 SimGui::HostDelegate::populateWeaponTypeList
void HostDelegate::populateWeaponTypeList()
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;
   GuiActiveArray *array = static_cast<GuiActiveArray *>( m_canvas->getContentControl()->findControlWithTag( IDSAA_WEAPON_LIST ) );
   array->extent.x = 0x146;
   array->setColumns( 1 );
   Point2I spacing( 5, 5 );
   array->spacing = spacing;
   Point2I cellSize( 0x13c, 0x14 );
   array->cellSize = cellSize;
   VectorPtr<SSWeaponTypeDefinition *> *types = &gSsWeaponTypes;
   Vector<SSHostListRow> rows( 5 );
   Int32 i;
   for( i = 0; i < types->size(); i++ )
   {
      if( (*types)[ i ]->weaponId >= 100 )
      {
         SSHostListRow row;
         row.key = (*types)[ i ]->weaponId;
         row.name = SimTagDictionary::getString( (*types)[ i ]->longNameTag );
         rows.push_back( row );
         (*types)[ i ]->allowed = 1;
      }
   }
   m_qsort( rows.address(), rows.size(), sizeof( SSHostListRow ), compareListRows );
   for( i = 0; i < rows.size(); i++ )
   {
      GuiButton *button = new GuiButton;
      manager->addObject( button );
      array->addObject( button );
      button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX_ALT );
      button->setText( rows[ i ].name );
      button->m_chatEntryClientId = rows[ i ].key;
      button->message = IDSAA_WEAPON_LIST;
      button->extent.x = 0x13b;
      button->m_checked = true;
      button->setUpdate();
   }
}

// One component section of the registry list: a heading label, then one
// check-box button per row.  The original function repeats this unrolled, seven times, one per collected vector.
#define HOST_REGISTRY_SECTION( headingTag, rows ) \
   heading = new SimpleText; \
   manager->addObject( heading ); \
   heading->setTextVDelta( -5 ); \
   heading->extent.x = 0x13b; \
   heading->setText( SimTagDictionary::getString( headingTag ) ); \
   heading->setFont( IDFNT_FONTIS_12_4 ); \
   array->addObject( heading ); \
   for( i = 0; i < rows.size(); i++ ) \
   { \
      GuiButton *button = new GuiButton; \
      manager->addObject( button ); \
      array->addObject( button ); \
      button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX_ALT ); \
      button->setText( rows[ i ].name ); \
      button->m_chatEntryClientId = rows[ i ].key; \
      button->message = IDSAA_COMPONENT_LIST; \
      button->extent.x = 0x13b; \
      button->m_checked = true; \
      button->setUpdate(); \
   }

// The registry list: every component entry sorted into one of seven lists by its type bit (0x10, 0x04, 0x20, 0x01, 0x08,
// 0x200, the rest), each list under a heading and sorted by name.  Every entry's permission byte is set as it is collected.
//@WRITTEN 0x005342bc SimGui::HostDelegate::buildHostScreenControls
void HostDelegate::buildHostScreenControls()
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;
   GuiActiveArray *array = static_cast<GuiActiveArray *>( m_canvas->getContentControl()->findControlWithTag( IDSAA_COMPONENT_LIST ) );
   array->extent.x = 0x146;
   array->setColumns( 1 );
   Point2I spacing( 5, 5 );
   array->spacing = spacing;
   Point2I cellSize( 0x13c, 0x14 );
   array->cellSize = cellSize;
   VectorPtr<SSComponent *> *components = &g_ssComponentEntries;
   Vector<SSHostListRow> reactorRows( 5 );
   Vector<SSHostListRow> engineRows( 5 );
   Vector<SSHostListRow> computerRows( 5 );
   Vector<SSHostListRow> armorRows( 5 );
   Vector<SSHostListRow> shieldRows( 5 );
   Vector<SSHostListRow> listOther( 5 );
   Vector<SSHostListRow> sensorRows( 5 );
   Int32 i;
   for( i = 0; i < components->size(); i++ )
   {
      SSHostListRow row;
      row.key = (*components)[ i ]->key;
      row.name = SimTagDictionary::getString( (*components)[ i ]->secondLabelTag );
      (*components)[ i ]->allowed = 1;
      UInt32 typeBit = (*components)[ i ]->typeBit;
      if( typeBit & CompTypeReactor )
         reactorRows.push_back( row );
      else if( typeBit & CompTypeEngine )
         engineRows.push_back( row );
      else if( typeBit & CompTypeComputer )
         computerRows.push_back( row );
      else if( typeBit & CompTypeArmor )
         armorRows.push_back( row );
      else if( typeBit & CompTypeShield )
         shieldRows.push_back( row );
      else if( typeBit & CompTypeSensor )
         sensorRows.push_back( row );
      else
         listOther.push_back( row );
   }
   m_qsort( reactorRows.address(), reactorRows.size(), sizeof( SSHostListRow ), compareListRows );
   m_qsort( engineRows.address(), engineRows.size(), sizeof( SSHostListRow ), compareListRows );
   m_qsort( computerRows.address(), computerRows.size(), sizeof( SSHostListRow ), compareListRows );
   m_qsort( armorRows.address(), armorRows.size(), sizeof( SSHostListRow ), compareListRows );
   m_qsort( shieldRows.address(), shieldRows.size(), sizeof( SSHostListRow ), compareListRows );
   m_qsort( listOther.address(), sensorRows.size(), sizeof( SSHostListRow ), compareListRows );    // original: the 0x200 list's count over the other list's rows
   m_qsort( listOther.address(), listOther.size(), sizeof( SSHostListRow ), compareListRows );
   SimpleText *heading;
   HOST_REGISTRY_SECTION( IDSTR_V_REACTOR, reactorRows )
   HOST_REGISTRY_SECTION( IDSTR_V_ENGINE, engineRows )
   HOST_REGISTRY_SECTION( IDSTR_V_COMPUTER, computerRows )
   HOST_REGISTRY_SECTION( IDSTR_V_ARMOR, armorRows )
   HOST_REGISTRY_SECTION( IDSTR_V_SHIELDS, shieldRows )
   HOST_REGISTRY_SECTION( IDSTR_V_SENSORS, sensorRows )
   HOST_REGISTRY_SECTION( IDSTR_SPECIAL, listOther )
}
#undef HOST_REGISTRY_SECTION

// The four team check boxes: each named by its team and checked from the matching
// $server::AllowTeam* switch (default on).
//@WRITTEN 0x00534e30 SimGui::HostDelegate::loadTeamAllowSettings
void HostDelegate::loadTeamAllowSettings()
{
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return;
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
   Point2I at( 5, 5 );
   for( Int32 i = 0; i < 4; i++ )
   {
      GuiButton *button = new GuiButton;
      manager->addObject( button );
      list->addObject( button );
      button->position = at;
      at.y += 0x14;
      button->applyControlStateAppearance( GUI_BUTTON_MODE_CHECK_BOX_ALT );
      button->setText( maskToTagString( 1 << i, manager ) );
      button->m_chatEntryClientId = 1 << i;
      button->message = IDSAA_TEAM_LIST;
      button->extent.x = 0x13b;
      switch( button->m_chatEntryClientId )
      {
         case TeamMaskRed:
            button->m_checked = Console->getBoolVariable( "$server::AllowTeamRed", true );
            button->setUpdate();
            break;
         case TeamMaskYellow:
            button->m_checked = Console->getBoolVariable( "$server::AllowTeamYellow", true );
            button->setUpdate();
            break;
         case TeamMaskBlue:
            button->m_checked = Console->getBoolVariable( "$server::AllowTeamBlue", true );
            button->setUpdate();
            break;
         case TeamMaskPurple:
            button->m_checked = Console->getBoolVariable( "$server::AllowTeamPurple", true );
            button->setUpdate();
            break;
      }
   }
}

//@WRITTEN 0x00534fb0 SimGui::HostDelegate::populateTransportList
void HostDelegate::populateTransportList()
{
   volatile bool flags[ 4 ];
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) );
   GuiTextList *list = combo->getContentTextList();
   list->clearEntries();
   ESCSDelegate *cDel = static_cast<ESCSDelegate *>( manager->findObject( "cDel" ) );
   flags[ 0 ] = Console->getBoolVariable( "$server::UDPActivate", false );
   flags[ 1 ] = Console->getBoolVariable( "$server::IPXActivate", false );
   flags[ 2 ] = cDel->hasTransportNamed( "IPX" );
   flags[ 3 ] = cDel->hasTransportNamed( "IP" );
   if( flags[ 3 ] )
   {
      list->addEntryBack( SimTagDictionary::getString( IDSTR_UDP ) );
      if( flags[ 0 ] )
         list->setSelectedIndex( list->getNumEntries() - 1 );
   }
   if( flags[ 2 ] )
   {
      list->addEntryBack( SimTagDictionary::getString( IDSTR_IPX ) );
      if( flags[ 1 ] )
         list->setSelectedIndex( list->getNumEntries() - 1 );
   }
   if( flags[ 3 ] && flags[ 2 ] )
   {
      list->addEntryBack( SimTagDictionary::getString( IDSTR_BOTH_IPX_UDP ) );
      if( flags[ 0 ] && flags[ 1 ] )
         list->setSelectedIndex( list->getNumEntries() - 1 );
   }
   if( list->getSelectedIndex() < 0 )
      list->setSelectedIndex( 0 );
   combo->updateTextFromListSelection();
}

// The vehicle filter buttons: re-checks the chassis boxes that fit `action` -- 0 clears every box, 1 the tanks and drones, 2
// the hercs, 3 the tech-letter 1 chassis, 4 the tech-letter 2 chassis -- and copies each box back into the chassis' permission byte.  The
// filters only ever check boxes; they never uncheck one.
//@WRITTEN 0x005350fc SimGui::HostDelegate::applyActionToVehicleListRows
void HostDelegate::applyActionToVehicleListRows( Int32 action )
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_VEHICLE_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         VehicleDefinition *def = ssVehicleDefRecord( button->m_chatEntryClientId );
         if( def )
         {
            switch( action )
            {
               case VehicleFilterClear:
                  button->m_checked = false;
                  button->setUpdate();
                  break;
               case VehicleFilterHercs:
                  if( def->family == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case VehicleFilterTanks:
                  if( def->family == 1 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case VehicleFilterHuman:
                  if( def->techMask & 2 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case VehicleFilterCybrid:
                  if( def->techMask & 1 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
            }
            def->allowed = button->m_checked;
         }
      }
   }
}

// The weapon-type filter buttons: `screen` 0 clears every box, 1 checks the types usable by more than one tech class, 2 / 3 / 4
// those of exactly tech class 2 / 1 / 4, 5 the ammunition weapons, 6 the energy weapons, 7 the unlocked ones plus types 0x6e and 0x96.  Each
// box is copied back into the type's permission byte.
//@WRITTEN 0x00535220 SimGui::HostDelegate::refreshTypeListForScreen
void HostDelegate::refreshTypeListForScreen( Int32 screen )
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_WEAPON_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         SSWeaponTypeDefinition *def = findGlobalTypeById( button->m_chatEntryClientId );
         if( def )
         {
            switch( screen )
            {
               case TypeFilterClear:
                  button->m_checked = false;
                  button->setUpdate();
                  break;
               case TypeFilterCommon:
               {
                  Int32 classes = 0;
                  if( def->classMask & 2 )
                     classes++;
                  if( def->classMask & 1 )
                     classes++;
                  if( def->classMask & 4 )
                     classes++;
                  if( classes > 1 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               }
               case TypeFilterHuman:
                  if( ( def->classMask & 2 ) && ( def->classMask & ~2 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case TypeFilterCybrid:
                  if( ( def->classMask & 1 ) && ( def->classMask & ~1 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case TypeFilterAlien:
                  if( ( def->classMask & 4 ) && ( def->classMask & ~4 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case TypeFilterAmmo:
                  if( def->usesAmmo )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case TypeFilterEnergy:
                  if( !def->usesAmmo )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case TypeFilterTargetLocking:
                  if( def->hasChargeTime || def->weaponId == 0x6e || def->weaponId == 0x96 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
            }
            def->allowed = button->m_checked;
         }
      }
   }
}

// The registry (component) filter buttons: `action` 0 clears every box, 1 checks the components for more than one tech class,
// 2 / 3 / 4 those of exactly tech class 2 / 1 / 4.  Each box is copied back into the component's permission byte.
//@WRITTEN 0x00535400 SimGui::HostDelegate::applyActionToRegistryListRows
void HostDelegate::applyActionToRegistryListRows( Int32 action )
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_COMPONENT_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         SSComponent *entry = findRegistryEntryByKey( button->m_chatEntryClientId );
         if( entry )
         {
            switch( action )
            {
               case RegistryFilterClear:
                  button->m_checked = false;
                  button->setUpdate();
                  break;
               case RegistryFilterCommon:
               {
                  Int32 classes = 0;
                  if( entry->techMask & 2 )
                     classes++;
                  if( entry->techMask & 1 )
                     classes++;
                  if( entry->techMask & 4 )
                     classes++;
                  if( classes > 1 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               }
               case RegistryFilterHuman:
                  if( ( entry->techMask & 2 ) && ( entry->techMask & ~2 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case RegistryFilterCybrid:
                  if( ( entry->techMask & 1 ) && ( entry->techMask & ~1 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
               case RegistryFilterAlien:
                  if( ( entry->techMask & 4 ) && ( entry->techMask & ~4 ) == 0 )
                  {
                     button->m_checked = true;
                     button->setUpdate();
                  }
                  break;
            }
            entry->allowed = button->m_checked;
         }
      }
   }
}

// The game-type combo: a deathmatch entry unless team play is allowed and deathmatch is not, a team entry
// when team play is allowed; the first is selected.
//@WRITTEN 0x00535550 SimGui::HostDelegate::populateGameTypeList
void HostDelegate::populateGameTypeList()
{
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_GAME_TYPE ) );
   GuiTextList *list = combo->getContentTextList();
   list->clearEntries();
   bool allowTeamPlay = Console->getBoolVariable( "$server::AllowTeamPlay", true );
   bool allowDeathmatch = Console->getBoolVariable( "$server::AllowDeathmatch", true );
   if( !allowTeamPlay || allowDeathmatch )
      list->addEntryBack( SimTagDictionary::getString( manager, IDSTR_DEATH_MATCH ) );
   if( allowTeamPlay )
      list->addEntryBack( SimTagDictionary::getString( manager, IDSTR_TEAM_PLAY ) );
   list->setSelectedIndex( 0 );
   combo->updateTextFromListSelection();
}

//@WRITTEN 0x005355ec SimGui::HostDelegate::updateMissionPreview
void HostDelegate::updateMissionPreview()
{
   Control *content = m_canvas->getContentControl();
   GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) );
   GuiTextList *list = combo->getContentTextList();
   BitmapCtrl *preview = static_cast<BitmapCtrl *>( content->findControlWithTag( IDSTR_PREVIEW ) );
   const char *mission = list->getSelectedText();
   preview->setVisible( mission != 0 );
   if( mission )
   {
      char buf[ 256 ] = "prev_";
      strcat( buf, mission );
      strcat( buf, ".bmp" );
      preview->setBitmap( buf );
   }
}

// Enables the screen's team and transport controls to fit the chosen game type and connection type: the team check boxes
// only for a team game, each re-read from its $server::DisableTeam* switch; the two port fields for the transports carried.
//@WRITTEN 0x0053568c SimGui::HostDelegate::loadTeamDisableSettings
void HostDelegate::loadTeamDisableSettings()
{
   Control *content = m_canvas->getContentControl();
   if( content->getTag() == IDSTR_HOST_MENU )
   {
      GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) );
      GuiTextList *list = combo->getContentTextList();
      ActiveCtrl *nameCtrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDSTR_CREATE_SERVER ) );
      bool udpPort;
      bool ipxPort;
      char text[ 82 ];
      static_cast<TextEdit *>( content->findControlWithTag( IDSTR_NUM_PLAYERS_ALLOW ) )->getText( text );
      combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_GAME_TYPE ) );
      list = combo->getContentTextList();
      const char *type = list->getSelectedText();
      bool teamGame = type && strcmp( type, SimTagDictionary::getString( manager, IDSTR_TEAM_PLAY ) ) == 0;
      ActiveCtrl *ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE ) );
      ctrl->active = teamGame;
      ctrl->setUpdate();
      ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_MASS ) );
      ctrl->active = teamGame;
      ctrl->setUpdate();
      nameCtrl->active = list->getSelectedText() != 0;
      nameCtrl->setUpdate();
      combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) );
      list = combo->getContentTextList();
      const char *transport = list->getSelectedText();
      udpPort = false;
      ipxPort = false;
      if( stricmp( transport, SimTagDictionary::getString( IDSTR_UDP ) ) == 0 )
         udpPort = true;
      else if( stricmp( transport, SimTagDictionary::getString( IDSTR_IPX ) ) == 0 )
         ipxPort = true;
      else
      {
         udpPort = true;
         ipxPort = true;
      }
      if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
         return;
      Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
      for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
      {
         // As in the original: a control that is not a button reaches setUpdate with a null pointer (the null test jumps
         // to the call); a button outside a team game is skipped before it.
         GuiButton *button = dynamic_cast<GuiButton *>( *i );
         if( button )
         {
            button->active = teamGame;
            if( !teamGame )
               continue;
            switch( button->m_chatEntryClientId )
            {
               case TeamMaskRed:
                  button->active = !Console->getBoolVariable( "$server::DisableTeamRed", false );
                  break;
               case TeamMaskYellow:
                  button->active = !Console->getBoolVariable( "$server::DisableTeamYellow", false );
                  break;
               case TeamMaskBlue:
                  button->active = !Console->getBoolVariable( "$server::DisableTeamBlue", false );
                  break;
               case TeamMaskPurple:
                  button->active = !Console->getBoolVariable( "$server::DisableTeamPurple", false );
                  break;
            }
         }
         button->setUpdate();
      }
      ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDSTR_UDP_PORT_NUMBER ) );
      if( ctrl )
      {
         ctrl->active = udpPort;
         ctrl->setUpdate();
      }
      ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDSTR_IPX_PORT ) );
      if( ctrl )
      {
         ctrl->active = ipxPort;
         ctrl->setUpdate();
      }
   }
}

// The host screen's button handler.  Each filter button applies its action to one of the three lists (vehicles, weapon types, registry),
// the tab buttons pick the visible page, the start button saves the rules and starts the server (after the optional record
// prompt), and every message that falls out of the switch goes on to Responder::onMessage.
//@WRITTEN 0x00535998 SimGui::HostDelegate::onMessage
DWORD HostDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_GAME_TYPE:
      {
         Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
         for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
         {
            GuiButton *button = dynamic_cast<GuiButton *>( *i );
            if( button )
            {
               button->m_checked = true;
               button->setUpdate();
               button->setUpdate();
            }
         }
         loadTeamDisableSettings();
         break;
      }
      case IDCBX_CONNECTION_LIST:
         loadTeamDisableSettings();
         break;
      case IDSAA_VEHICLE_LIST:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         ssVehicleDefRecord( button->m_chatEntryClientId )->allowed = button->m_checked;
         break;
      }
      case IDSAA_WEAPON_LIST:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         findGlobalTypeById( button->m_chatEntryClientId )->allowed = button->m_checked;
         break;
      }
      case IDSAA_COMPONENT_LIST:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         findRegistryEntryByKey( button->m_chatEntryClientId )->allowed = button->m_checked;
         break;
      }
      case IDSTR_ALL_HERCS:
         applyActionToVehicleListRows( VehicleFilterHercs );
         break;
      case IDSTR_ALL_TANKS:
         applyActionToVehicleListRows( VehicleFilterTanks );
         break;
      case IDBTN_VEH_ALL_CLEAR:
         applyActionToVehicleListRows( VehicleFilterClear );
         break;
      case IDBTN_VEH_ALL_HUMAN:
         applyActionToVehicleListRows( VehicleFilterHuman );
         break;
      case IDBTN_VEH_ALL_CYBRID:
         applyActionToVehicleListRows( VehicleFilterCybrid );
         break;
      case IDBTN_WEA_ALL_CLEAR:
         refreshTypeListForScreen( TypeFilterClear );
         break;
      case IDBTN_WEA_ALL_HUMAN:
         refreshTypeListForScreen( TypeFilterHuman );
         break;
      case IDBTN_WEA_ALL_CYBRID:
         refreshTypeListForScreen( TypeFilterCybrid );
         break;
      case IDBTN_WEA_ALL_ALIEN:
         refreshTypeListForScreen( TypeFilterAlien );
         break;
      case IDBTN_WEA_ALL_COMMON:
         refreshTypeListForScreen( TypeFilterCommon );
         break;
      case IDSTR_ALL_AMMO_BASED:
         refreshTypeListForScreen( TypeFilterAmmo );
         break;
      case IDSTR_ALL_ENERGY_BASED:
         refreshTypeListForScreen( TypeFilterEnergy );
         break;
      case IDSTR_ALL_TARGET_LOCKING:
         refreshTypeListForScreen( TypeFilterTargetLocking );
         break;
      case IDBTN_COM_ALL_CLEAR:
         applyActionToRegistryListRows( RegistryFilterClear );
         break;
      case IDBTN_COM_ALL_HUMAN:
         applyActionToRegistryListRows( RegistryFilterHuman );
         break;
      case IDBTN_COM_ALL_CYBRID:
         applyActionToRegistryListRows( RegistryFilterCybrid );
         break;
      case IDBTN_COM_ALL_ALIEN:
         applyActionToRegistryListRows( RegistryFilterAlien );
         break;
      case IDBTN_COM_ALL_COMMON:
         applyActionToRegistryListRows( RegistryFilterCommon );
         break;
      case IDHMT_VEHICLE:
         selectExclusiveTabByTag( IDHMP_VEHICLE );
         break;
      case IDHMT_BASIC:
         selectExclusiveTabByTag( IDHMP_BASIC );
         break;
      case IDHMT_ADVANCED:
         selectExclusiveTabByTag( IDHMP_ADVANCED );
         break;
      case IDHMT_WEAPON:
         selectExclusiveTabByTag( IDHMP_WEAPON );
         break;
      case IDHMT_COMPONENT:
         selectExclusiveTabByTag( IDHMP_COMPONENT );
         break;
      case IDSTR_CREATE_SERVER:
         if( getSelectedMissionName() )
         {
            if( !Console->getBoolVariable( "$IRC::OnInSim", false ) )
               IRCClient::find( manager )->disconnect();
            saveServerGameRules();
            exportServerPrefs();
            if( Console->getBoolVariable( "$Pref::PromptToRecord", false ) )
               Console->evaluate( "GuiPushDialog(simCanvas, \"MPRecord.dlg\");", false );
            else
               setupWaitRoomCallbacks();
         }
         break;
      case IDGUI_MAIN_MENU:
         Console->setIntVariable( "$Gui::MainMenuTab", IDMMT_MP );
         saveServerGameRules();
         exportServerPrefs();
         break;
      case IDSTR_SCENARIO:
         saveServerGameRules();
         exportServerPrefs();
         setDefaultMissionOptions();
         updateMissionPreview();
      default:
         loadTeamDisableSettings();
   }
   return Parent::onMessage( sender, msg );
}

// After a mission is picked: both game types are allowed again, the mission's script is run for its own defaults (the do-nothing
// setDefaultMission* functions are defined first, so a script without them is harmless), the three permission lists and the screen are
// reloaded, and the team check boxes take the script's $server::AllowTeam* switches (default on).
//@WRITTEN 0x00535ea0 SimGui::HostDelegate::setDefaultMissionOptions
void HostDelegate::setDefaultMissionOptions()
{
   const char *mission = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) )->getContentTextList()->getSelectedText();
   if( mission && *mission )
   {
      Console->setBoolVariable( "$server::AllowDeathmatch", true );
      Console->setBoolVariable( "$server::AllowTeamPlay", true );
      Console->evaluate( "function setDefaultMissionOptions() { }" );
      Console->evaluate( "function setDefaultMissionItems() { }" );
      Console->setVariable( "$temp", mission );
      Console->evaluate( "exec(strcat($temp, \".cs\"));" );
      Console->evaluate( "setDefaultMissionOptions();" );
      Console->evaluate( "setDefaultMissionItems();" );
      refreshHostVehicleList();
      refreshHostTypeList();
      refreshHostRegistryList();
      reloadServerPrefs( false );
      if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      {
         Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
         for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
         {
            GuiButton *button = dynamic_cast<GuiButton *>( *i );
            if( button )
            {
               switch( button->m_chatEntryClientId )
               {
                  case TeamMaskRed:
                     button->m_checked = Console->getBoolVariable( "$server::AllowTeamRed", true );
                     button->setUpdate();
                     break;
                  case TeamMaskYellow:
                     button->m_checked = Console->getBoolVariable( "$server::AllowTeamYellow", true );
                     button->setUpdate();
                     break;
                  case TeamMaskBlue:
                     button->m_checked = Console->getBoolVariable( "$server::AllowTeamBlue", true );
                     button->setUpdate();
                     break;
                  case TeamMaskPurple:
                     button->m_checked = Console->getBoolVariable( "$server::AllowTeamPurple", true );
                     button->setUpdate();
                     break;
               }
            }
         }
      }
   }
}

//@WRITTEN 0x005360a4 SimGui::HostDelegate::onNewContentControl
void HostDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   if( newGui )
   {
      if( newGui->getTag() == IDSTR_HOST_MENU )
      {
#if STARSIEGE_VERSION >= 1004
         // 1.004 reloads the game data, then the default vehicles, each time the host screen opens
         gDatScriptsLoading = true;
         Console->evaluate( "exec(\"datLoad.cs\");", true, 0, 0 );
         gDatScriptsLoading = false;
#endif
         populateMissionList();
         clearMissionCyclingVars();
         populateVehicleList();
         buildHostScreenControls();
         populateWeaponTypeList();
#if STARSIEGE_VERSION >= 1004
         Console->evaluate( "exec(\"defaultVehicles.cs\");", true, 0, 0 );
#endif
         loadTeamAllowSettings();
         reloadServerPrefs( true );
         populateTransportList();
         loadTeamDisableSettings();
         refreshHostVehicleList();
         refreshHostTypeList();
         refreshHostRegistryList();
         Control *name = newGui->findControlWithTag( IDSTR_CREATE_SERVER );
         if( static_cast<ActiveCtrl *>( name )->active )
            m_canvas->makeFirstResponder( name );
         focusControlByTagIfEnabled( IDHMT_BASIC );
      }
   }
}

//@WRITTEN 0x00530acc SimGui::HostDelegate::~HostDelegate
// The destructor is the compiler's own, as JoinDelegate's: the original one has no vtable-pointer stores before SimObject's
// destructor, which an explicit ~HostDelegate() adds.

//@WRITTEN 0x0053614c SimGui::HostDelegate::onAdd
bool HostDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   Console->setBoolVariable( "$Gui::PromptedForRecord", false );
   return true;
}

// Writes the $server:: variables to serverPrefs.cs, from the host screen only.
//@WRITTEN 0x00536198 SimGui::HostDelegate::exportServerPrefs
void HostDelegate::exportServerPrefs()
{
   Control *content = m_canvas->getContentControl();
   if( content->getTag() == IDSTR_HOST_MENU )
      Console->evaluate( "export(\"$server::*\",\"serverPrefs.cs\");", false );
}

// Reloads the screen from the server preferences.  With `refresh` the preference scripts are run again first: the mission the prefs name is
// selected, its script is executed for its default options (the game-type switches and team disables survive it), and the name, password
// and port fields are refilled; the rest runs either way.
//@WRITTEN 0x005361c4 SimGui::HostDelegate::reloadServerPrefs
void HostDelegate::reloadServerPrefs( bool refresh )
{
   Control *content = m_canvas->getContentControl();
   GuiComboBox *combo;
   GuiTextList *list;
   SimpleText *field;
   const char *text;
   bool allowDeathmatch;
   bool allowTeamPlay;
   bool disableRed;
   bool disableYellow;
   bool disablePurple;
   bool disableBlue;
   HostToggle *toggle;
   long value;
   bool blank;
   bool numeric;
   if( content->getTag() == IDSTR_HOST_MENU )
   {
      if( refresh )
      {
         Console->evaluate( "purgeResources();", false );
         Console->evaluate( "purgeResources();", false );
         Console->evaluate( "loadServerPref();", false );
         Console->evaluate( "loadPlayerPref();", false );
         combo = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_SCENARIO ) );
         list = combo->getContentTextList();
         text = Console->getVariable( "$server::Mission" );
         if( text )
         {
            Int32 index = list->findEntry( text );
            if( index >= 0 )
            {
               list->setSelectedIndex( index );
               combo->updateTextFromListSelection();
               updateMissionPreview();
            }
         }
         if( list->getSelectedText() )
         {
            Console->evaluate( "function setDefaultMissionItems() { }" );
            Console->evaluate( "function setDefaultMissionOptions() { }" );
            Console->setVariable( "$temp", list->getSelectedText() );
            Console->evaluate( "exec(strcat($temp, \".cs\"));" );
            Console->evaluate( "setDefaultMissionOptions();" );
            Console->evaluate( "setDefaultMissionItems();" );
            allowDeathmatch = Console->getBoolVariable( "$server::AllowDeathmatch", true );
            allowTeamPlay = Console->getBoolVariable( "$server::AllowTeamPlay", true );
            disableRed = Console->getBoolVariable( "$server::disableTeamRed", false );
            disableYellow = Console->getBoolVariable( "$server::disableTeamYellow", false );
            disablePurple = Console->getBoolVariable( "$server::disableTeamPurple", false );
            disableBlue = Console->getBoolVariable( "$server::disableTeamBlue", false );
            Console->evaluate( "purgeResources();", false );
            Console->evaluate( "purgeResources();", false );
            Console->evaluate( "loadServerPref();", false );
            Console->evaluate( "loadPlayerPref();", false );
            Console->setBoolVariable( "$server::AllowDeathmatch", allowDeathmatch );
            Console->setBoolVariable( "$server::AllowTeamPlay", allowTeamPlay );
            // The original restore of the four team switches calls getBoolVariable, not setBoolVariable: the saved values are never put back.
            Console->getBoolVariable( "$server::disableTeamRed", disableRed );
            Console->getBoolVariable( "$server::disableTeamYellow", disableYellow );
            Console->getBoolVariable( "$server::disableTeamPurple", disablePurple );
            Console->getBoolVariable( "$server::disableTeamBlue", disableBlue );
         }
         field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_SERVER_NAME ) );
         text = Console->getVariable( "$server::HostName" );
         if( text )
            field->setText( text );
         field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_PASSWORD ) );
         text = Console->getVariable( "$server::Password" );
         if( text )
            field->setText( text );
         field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_UDP_PORT_NUMBER ) );
         text = Console->getVariable( "$server::UDPPortNumber" );
         if( *text )
            field->setText( text );
         field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_IPX_PORT ) );
         text = Console->getVariable( "$server::IPXPortNumber" );
         if( *text )
            field->setText( text );
      }
      populateGameTypeList();
      combo = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_GAME_TYPE ) );
      list = combo->getContentTextList();
      bool teamPlay = Console->getBoolVariable( "$server::TeamPlay", false );
      Int32 typeIndex = list->findEntry( SimTagDictionary::getString( manager, teamPlay ? IDSTR_TEAM_PLAY : IDSTR_DEATH_MATCH ) );
      if( typeIndex >= 0 )
      {
         list->setSelectedIndex( typeIndex );
         combo->updateTextFromListSelection();
      }
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_NUM_PLAYERS_ALLOW ) );
      text = Console->getVariable( "$server::MaxPlayers" );
      if( *text )
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_FRAG_LIMIT ) );
      text = Console->getVariable( "$server::FragLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_SPAWN_LIMIT ) );
      text = Console->getVariable( "$server::SpawnLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_TIME_LIMIT ) );
      text = Console->getVariable( "$server::TimeLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      toggle = static_cast<HostToggle *>( content->findControlWithTag( IDSTR_DROP_IN_PROGRESS ) );
      toggle->state = Console->getBoolVariable( "$server::DropInProgress", true );
      toggle = static_cast<HostToggle *>( content->findControlWithTag( IDSTR_ALLOW_MIXED_TECH ) );
      toggle->state = Console->getBoolVariable( "$server::AllowMixedTech", true );
      toggle = static_cast<HostToggle *>( content->findControlWithTag( IDSTR_FACTORY_VEH_ONLY ) );
      toggle->state = Console->getBoolVariable( "$server::FactoryVehOnly", false );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_OPT_TECH_LEVEL_LIM ) );
      text = Console->getVariable( "$server::TechLevelLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_OPT_COMBAT_VALUE_LIM ) );
      text = Console->getVariable( "$server::CombatValueLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDSTR_OPT_MASS_LIM ) );
      text = Console->getVariable( "$server::MassLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE ) );
      text = Console->getVariable( "$server::TeamCombatValueLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
      field = static_cast<SimpleText *>( content->findControlWithTag( IDEDT_TEAM_MASS ) );
      text = Console->getVariable( "$server::TeamMassLimit" );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         field->setText( "" );
      else
         field->setText( text );
   }
}

//@WRITTEN 0x00536988 SimGui::HostDelegate::getSelectedMissionName
bool HostDelegate::getSelectedMissionName()
{
   Control *ctl;
   Control *content = m_canvas->getContentControl();
   if( content->getTag() != IDSTR_HOST_MENU )
      return false;
   const char *mission = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_SCENARIO ) )->getContentTextList()->getSelectedText();
   if( !mission || !*mission )
   {
      setHostErrorMessage( HostErrorNoMission );
      return false;
   }
   const char *type = static_cast<GuiComboBox *>( content->findControlWithTag( IDSTR_GAME_TYPE ) )->getContentTextList()->getSelectedText();
   bool teamGame = type && strcmp( type, SimTagDictionary::getString( manager, IDSTR_TEAM_PLAY ) ) == 0;
   char text[ 82 ];
   long value;
   text[ 81 ] = 0;
   ctl = content->findControlWithTag( IDSTR_UDP_PORT_NUMBER );
   if( static_cast<ActiveCtrl *>( ctl )->active )
   {
      static_cast<TextEdit *>( ctl )->getText( text );
      if( !tryParseLong( text, &value ) )
      {
         setHostErrorMessage( HostErrorUdpPort );
         return false;
      }
   }
   ctl = content->findControlWithTag( IDSTR_IPX_PORT );
   if( static_cast<ActiveCtrl *>( ctl )->active )
   {
      static_cast<TextEdit *>( ctl )->getText( text );
      if( !tryParseLong( text, &value ) )
      {
         setHostErrorMessage( HostErrorIpxPort );
         return false;
      }
   }
   ctl = content->findControlWithTag( IDSTR_FRAG_LIMIT );
   static_cast<TextEdit *>( ctl )->getText( text );
   bool blank = isStringAllWhitespace( text );
   bool numeric = tryParseLong( text, &value );
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric )
   {
      setHostErrorMessage( HostErrorFragLimit );
      return false;
   }
   ctl = content->findControlWithTag( IDSTR_TIME_LIMIT );
   static_cast<TextEdit *>( ctl )->getText( text );
   blank = isStringAllWhitespace( text );
   numeric = tryParseLong( text, &value );
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric || ( numeric && value > 0x5a0 ) )
   {
      setHostErrorMessage( HostErrorTimeLimit );
      return false;
   }
   ctl = content->findControlWithTag( IDSTR_OPT_TECH_LEVEL_LIM );
   static_cast<TextEdit *>( ctl )->getText( text );
   blank = isStringAllWhitespace( text );
   numeric = tryParseLong( text, &value );
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric || ( numeric && value > 10 ) )
   {
      setHostErrorMessage( HostErrorTechLevelLimit );
      return false;
   }
   ctl = content->findControlWithTag( IDSTR_OPT_COMBAT_VALUE_LIM );
   static_cast<TextEdit *>( ctl )->getText( text );
   blank = isStringAllWhitespace( text );
   numeric = tryParseLong( text, &value );
   long combatLimit = value;
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric )
   {
      setHostErrorMessage( HostErrorCombatValueLimit );
      return false;
   }
   ctl = content->findControlWithTag( IDSTR_OPT_MASS_LIM );
   static_cast<TextEdit *>( ctl )->getText( text );
   blank = isStringAllWhitespace( text );
   numeric = tryParseLong( text, &value );
   long massLimit = value;
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric )
   {
      setHostErrorMessage( HostErrorMassLimit );
      return false;
   }
   ctl = content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE );
   if( teamGame )
   {
      static_cast<TextEdit *>( ctl )->getText( text );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         static_cast<TextEdit *>( ctl )->setText( "" );
      else if( !numeric )
      {
         setHostErrorMessage( HostErrorTeamCombatValueLimit );
         return false;
      }
      else if( value && value < combatLimit )
      {
         setHostErrorMessage( HostErrorCombatLessThanPlayer );
         return false;
      }
   }
   ctl = content->findControlWithTag( IDEDT_TEAM_MASS );
   if( teamGame )
   {
      static_cast<TextEdit *>( ctl )->getText( text );
      blank = isStringAllWhitespace( text );
      numeric = tryParseLong( text, &value );
      if( blank || ( numeric && value == 0 ) )
         static_cast<TextEdit *>( ctl )->setText( "" );
      else if( !numeric )
      {
         setHostErrorMessage( HostErrorTeamMassLimit );
         return false;
      }
      else if( value && value < massLimit )
      {
         setHostErrorMessage( HostErrorMassLessThanPlayer );
         return false;
      }
   }
   ctl = content->findControlWithTag( IDSTR_NUM_PLAYERS_ALLOW );
   static_cast<TextEdit *>( ctl )->getText( text );
   numeric = tryParseLong( text, &value );
   if( !( numeric && value >= 1 && Console->getIntVariable( "$server::NoneDedicatedPlayerLimit", 16 ) >= value ) )
   {
      setHostErrorMessage( HostErrorMaxPlayer );
      return false;
   }
   if( static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) )->getContentTextList()->getSelectedIndex() < 0 )
   {
      setHostErrorMessage( HostErrorNoConnectType );
      return false;
   }
   Int32 checked;
   if( teamGame && !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
      checked = 0;
      for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
      {
         GuiButton *button = dynamic_cast<GuiButton *>( *i );
         if( button && button->m_checked )
            checked++;
      }
      if( checked < 2 )
      {
         setHostErrorMessage( HostErrorNumTeamAllowed );
         return false;
      }
   }
   ctl = m_canvas->getContentControl()->findControlWithTag( IDSAA_VEHICLE_LIST );
   checked = 0;
   for( Control::iterator i = ctl->begin(); i < ctl->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button && button->m_checked )
         checked++;
   }
   if( !( checked >= 1 ) )
   {
      setHostErrorMessage( HostErrorNumVehiclesAllowed );
      return false;
   }
   ctl = m_canvas->getContentControl()->findControlWithTag( IDSAA_WEAPON_LIST );
   checked = 0;
   for( Control::iterator i = ctl->begin(); i < ctl->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button && button->m_checked )
         checked++;
   }
   if( !( checked >= 1 ) )
   {
      setHostErrorMessage( HostErrorNumWeaponsAllowed );
      return false;
   }
   ctl = m_canvas->getContentControl()->findControlWithTag( IDSAA_COMPONENT_LIST );
   Int32 classA = 0;
   Int32 classB = 0;
   Int32 classC = 0;
   for( Control::iterator i = ctl->begin(); i < ctl->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button && button->m_checked )
      {
         SSComponent *entry = findRegistryEntryByKey( button->m_chatEntryClientId );
         if( entry->typeBit & CompTypeReactor )
            classA++;
         else if( entry->typeBit & CompTypeEngine )
            classB++;
         else if( entry->typeBit & CompTypeComputer )
            classC++;
      }
   }
   ctl = content->findControlWithTag( IDSTR_SPAWN_LIMIT );
   static_cast<TextEdit *>( ctl )->getText( text );
   blank = isStringAllWhitespace( text );
   numeric = tryParseLong( text, &value );
   if( blank || ( numeric && value == 0 ) )
      static_cast<TextEdit *>( ctl )->setText( "" );
   else if( !numeric )
   {
      setHostErrorMessage( HostErrorSpawnLimitInput );
      return false;
   }
   if( !( classA >= 1 ) )
   {
      setHostErrorMessage( HostErrorNumReactorsAllowed );
      return false;
   }
   if( !( classB >= 1 ) )
   {
      setHostErrorMessage( HostErrorNumEnginesAllowed );
      return false;
   }
   if( !( classC >= 1 ) )
   {
      setHostErrorMessage( HostErrorNumComputersAllowed );
      return false;
   }
   return true;
}

static inline long parseLong( const char *text )
{
   return atol( text );
}

// Leading white space, one or more digits, trailing white space and nothing else: stores atol of the text and returns true.
//@WRITTEN 0x0053720c SimGui::HostDelegate::tryParseLong
bool HostDelegate::tryParseLong( const char *text, long *value )
{
   Int32 length = strlen( text );
   bool numeric = false;
   Int32 i = 0;
   for( ; i < length; i++ )
   {
      if( !isspace( text[ i ] ) )
         break;
   }
   for( ; i < length; i++ )
   {
      if( !isdigit( text[ i ] ) )
         break;
      numeric = true;
   }
   for( ; i < length; i++ )
   {
      if( !isspace( text[ i ] ) )
      {
         numeric = false;
         break;
      }
   }
   if( numeric )
      *value = parseLong( text );
   return numeric;
}

// True when every character is white space (an empty string included).
//@WRITTEN 0x00537290 SimGui::HostDelegate::isStringAllWhitespace
bool HostDelegate::isStringAllWhitespace( const char *text )
{
   Int32 length = strlen( text );
   for( Int32 i = 0; i < length; i++ )
   {
      if( !isspace( text[ i ] ) )
         return false;
   }
   return true;
}

// Posts the error dialog for host-screen validation code `code`: Dlg::Error is set to the message (tag-dictionary text) and the canvas is
// sent 0x1adb4.  Code 4 formats the player limit into its text; a code outside 1..21 posts the dialog with Dlg::Error unchanged.
//@WRITTEN 0x005372c0 SimGui::HostDelegate::setHostErrorMessage
void HostDelegate::setHostErrorMessage( Int32 code )
{
   char text[ 1024 ];
   switch( code )
   {
      case HostErrorNoConnectType:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NO_CONNECT_TYPE ) );
         break;
      case HostErrorIpxPort:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_IPX_PORT_NUMBER ) );
         break;
      case HostErrorUdpPort:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_UDP_PORT_NUMBER ) );
         break;
      case HostErrorMaxPlayer:
         sprintf( text, SimTagDictionary::getString( IDSTR_INVALID_MAX_PLAYER ), Console->getIntVariable( "$server::NoneDedicatedPlayerLimit", 16 ) );
         Console->setVariable( "Dlg::Error", text );
         break;
      case HostErrorFragLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_FRAG_LIMIT ) );
         break;
      case HostErrorTimeLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_TIME_LIMIT ) );
         break;
      case HostErrorSpawnLimitInput:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_SPAWN_LIMIT_INPUT ) );
         break;
      case HostErrorTechLevelLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_TECH_LEVEL_LIMIT ) );
         break;
      case HostErrorCombatValueLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_COMBAT_VALUE_LIMIT ) );
         break;
      case HostErrorMassLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_MASS_LIMIT ) );
         break;
      case HostErrorTeamCombatValueLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_TEAM_COMBAT_VALUE_LIMIT ) );
         break;
      case HostErrorTeamMassLimit:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_TEAM_MASS_LIMIT ) );
         break;
      case HostErrorNumTeamAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_TEAM_ALLOWED ) );
         break;
      case HostErrorNumVehiclesAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_VEHICLES_ALLOWED ) );
         break;
      case HostErrorNoMission:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NO_MISSION ) );
         break;
      case HostErrorNumWeaponsAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_WEAPONS_ALLOWED ) );
         break;
      case HostErrorNumReactorsAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_REACTORS_ALLOWED ) );
         break;
      case HostErrorNumEnginesAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_ENGINES_ALLOWED ) );
         break;
      case HostErrorNumComputersAllowed:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_NUM_COMPUTERS_ALLOWED ) );
         break;
      case HostErrorMassLessThanPlayer:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_MASS_LESS_THEN_PLAYER ) );
         break;
      case HostErrorCombatLessThanPlayer:
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_INVALID_COMBAT_LESS_THEN_PLAYER ) );
         break;
   }
   m_canvas->onMessage( 0, IDDLG_ERROR );
}

// The wait-room record prompt is shown the first time only; $Gui::PromptedForRecord is set when it is.
//@WRITTEN 0x00537600 SimGui::HostDelegate::onDialogPop
Int32 HostDelegate::onDialogPop( Control *dialog, Int32 message )
{
   switch( dialog->getTag() )
   {
      case IDDLG_MP_RECORD:
         if( !Console->getBoolVariable( "$Gui::PromptedForRecord", false ) )
         {
            Console->setBoolVariable( "$Gui::PromptedForRecord", true );
            setupWaitRoomCallbacks();
         }
         break;
   }
   return 0;
}

// The permission byte is copied as a byte, through a byte local, into the check box's state (the definitions declare it UInt8, not bool).
//@WRITTEN 0x00537644 SimGui::HostDelegate::refreshHostVehicleList
void HostDelegate::refreshHostVehicleList()
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_VEHICLE_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         bool allowed = ssVehicleDefRecord( button->m_chatEntryClientId )->allowed;
         button->m_checked = allowed;
         button->setUpdate();
         button->setUpdate();
      }
   }
}

//@WRITTEN 0x005376cc SimGui::HostDelegate::refreshHostTypeList
void HostDelegate::refreshHostTypeList()
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_WEAPON_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         bool allowed = findGlobalTypeById( button->m_chatEntryClientId )->allowed;
         button->m_checked = allowed;
         button->setUpdate();
         button->setUpdate();
      }
   }
}

//@WRITTEN 0x00537754 SimGui::HostDelegate::refreshHostRegistryList
void HostDelegate::refreshHostRegistryList()
{
   Control *list = m_canvas->getContentControl()->findControlWithTag( IDSAA_COMPONENT_LIST );
   for( Control::iterator i = list->begin(); i < list->end(); i++ )
   {
      GuiButton *button = dynamic_cast<GuiButton *>( *i );
      if( button )
      {
         bool allowed = findRegistryEntryByKey( button->m_chatEntryClientId )->allowed;
         button->m_checked = allowed;
         button->setUpdate();
         button->setUpdate();
      }
   }
}
} // namespace SimGui

// HostDelegate is registered under the name "SimGui::HostDelegate", tag 'DGho', from outside the
// namespace, as ssJoinDelegate.cpp does.
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

