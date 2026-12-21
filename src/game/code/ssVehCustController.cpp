//
// ssShellControls.cpp -- see inc/ssShellControls.h for the corrected mapping and the read chain.
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssServerSettings.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <guiButton.h>
#include <ssPlayerRep.h>
#include <ssVehicleClass.h>
#include <simGuiTextWrap.h>
#include <guiTitleWin.h>
#include <guiTabCtrl.h>
#include <guiTextEdit.h>
#include <ssMissionBriefState.h>
#include <ssConnectRequest.h>
#include <ssHercQuery.h>
#include <weaponArray.h>
#include <simGame.h>
SSWeaponTypeDefinition *findGlobalTypeById( Int32 typeId );

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp
SSComponent *findRegistryEntryByKey( Int32 key );

SaveGame::Inventory g_ssDepotAvailabilityRecord;

// The original controls look the PlayerManager up the same way everywhere: `manager->findObject( 0x273 )`, then a __DynamicCast from SimObject
// to PlayerManager, with the manager copied into a callee-saved register first.  That copy is what an inline
// Function taking the manager compiles to (a local variable does the same; the plain expression `manager->findObject(...)` does not), so the sites
// call this.  The tree's PlayerManager::get (PlayerManager.h) is the Tribes C cast, which the original callers do not use; it is left alone because
// ~50 objects include that header.  (Also defined, identically, in simGuiPersTags.cpp / ssShellControls.cpp.)
static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

extern "C" VehicleDefinition *ssVehicleDefRecord( Int32 in_id );
extern void stripDisallowedLoadout( SimManager *manager, Vehicle *vehicle, bool quiet );
// The depot screen delegate's callees (SimGui::VehDepotDelegate, ssVehDepotDelegate.cpp).  Appended past the last function so no earlier line moves.
#include <ssVehicleSelectIo.h>

#define GUI_VEHICLE_FILE_FORMAT "vehicles\\%s.veh"
#define GUI_VEHICLE_SEARCH_PATH_VARIABLE "$consoleWorld::defaultSearchPath"
#define SS_MOUNTABLE_TYPE_ENGINE 0x00000004         // gSsMountableTypes bits
#define SS_MOUNTABLE_TYPE_REACTOR 0x00000010
#define SS_MOUNTABLE_TYPE_COMPUTER 0x00000020

namespace SimGui
{

const char *getOrCreateVehicleFileName( Vehicle *vehicle );
void setVehicleFileName( Vehicle *vehicle, const char *vehicleName );
void stripVehicleFileExtension( GuiVehCustController *, char *name );

#define GUI_VEHICLE_VIEW_PREVIEW_TILT 0.27f
#define GUI_VEHICLE_VIEW_PREVIEW_HEADING 3.68f
#define GUI_VEHICLE_COMPONENT_SLOT_COUNT 8
#define GUI_VEHICLE_COMPONENT_SLOT_LAST_TAG ( IDVCZ_VEH_BTN_SPECIAL_1 + GUI_VEHICLE_COMPONENT_SLOT_COUNT - 1 )
#define GUI_VEHICLE_WEAPON_SLOT_COUNT 6
#define GUI_VEHICLE_WEAPON_SLOT_LAST_TAG ( IDVCZ_VEH_BTN_MOUNT_1 + GUI_VEHICLE_WEAPON_SLOT_COUNT - 1 )
#define GUI_VEHICLE_SKIN_RESOURCE_PREFIX "skins\\"
#define GUI_VEHICLE_SKIN_RESOURCE_PREFIX_LENGTH ( sizeof( GUI_VEHICLE_SKIN_RESOURCE_PREFIX ) - 1 )
#define GUI_VEHICLE_ROW_TOP_OFFSET 0x1a
#define GUI_VEHICLE_ROW_LEFT_OFFSET 1
#define GUI_VEHICLE_ROW_SPACING_BASE 0x0f

void __fastcall setGuiButtonSecondaryText( SimpleText *button, const char *source );
void __fastcall setGuiButtonSizeDisplayName( Control *control, const char *source );

static inline MountPoint *slotAt( Vector<MountPoint> &slots, Int32 index )
{
   return index < 0 || index >= slots.size() ? 0 : &slots[ index ];
}

// The slot-name loop reloads the vehicle after its null test and holds it across both bounds checks:
// an inlined accessor argument, which the test load does not feed.
static inline MountPoint *mountSlot( Vehicle *vehicle, Int32 index )
{
   return index < 0 || index >= vehicle->mountState.mountPointSlots.size() ? 0 : &vehicle->mountState.mountPointSlots[ index ];
}

// The constructor's stores (see the layout in ssShellControls.h); m_vehicleRowTopOffset is set by the
// first read, not by the constructor.
//@WRITTEN 0x004f0ac0 GuiVehCustController::GuiVehCustController
GuiVehCustController::GuiVehCustController()
{
   m_selectedSlotVehicle = 0;
   m_techLevel = 0;
   m_combatValueLimit = 0;
   m_massLimit = 0;
   m_selectedItemCode = 0;
   m_skinName = 0;
   m_changed = false;
   m_selectedDepotPageTag = IDVCZ_VEH_PANEL;
   m_showStatBars = false;
   m_combatValueThreshold = 0;
   m_massThreshold = 0;
   m_combatValue = 0;
   m_mass = 0;
   m_vehicleRowSpacingAdjustment = 0;
   m_serverLimitsActive = false;
   m_previewViewVisible = false;
   m_previewViewStale = true;
   m_vehicleSaved = false;
}

// The three tables' reach in the depot: a stored squad vehicle returns its parts to the availability counts it was built from.
#define GUI_VEHICLE_SQUAD_VEHICLE_COUNT 4
#define GUI_VEHICLE_HUDPREF_WEAPON_COUNT 12
#define GUI_VEHICLE_HUDPREF_GROUP_LAST 3
#define GUI_VEHICLE_STASH_TECH_LEVEL 0x80

// Control::onAdd, then the availability counts start empty; a campaign fills them from the profile's inventory.
//@WRITTEN 0x004f0b68 GuiVehCustController::onAdd
bool GuiVehCustController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   g_ssDepotAvailabilityRecord.clearQuotas();
   if( isCampaignProfileActive() )
      loadCurrentVehicleDef();
   return true;
}

// The selected vehicle is released (no longer notified, deleted by the manager) before Control::onRemove.
//@WRITTEN 0x004f0b98 GuiVehCustController::onRemove
void GuiVehCustController::onRemove()
{
   if( m_selectedSlotVehicle )
   {
      clearNotify( m_selectedSlotVehicle );
      manager->deleteObject( m_selectedSlotVehicle );
   }
   m_selectedSlotVehicle = 0;
   Parent::onRemove();
}

// The engine page, every slot button refreshed (hidden without a vehicle), the text field cleared and
// the weapon-group preferences of the previous vehicle forgotten.  Control::onWake is not called.
//@WRITTEN 0x004f0bd0 GuiVehCustController::onWake
void GuiVehCustController::onWake()
{
   showVehicleDepotPage( IDVCZ_VEH_PANEL );
   refreshVehicleConfigDisplay();
   TextWrap *text = dynamic_cast<TextWrap *>( findControlWithTag( IDVCZ_TD_VEH_NAME ) );
   if( text )
      text->setText( 0 );
   removeHudPrefVariables();
}

//@WRITTEN 0x004f0c2c isCampaignProfileActive
bool isCampaignProfileActive()
{
   if( gCampaignRoster.saveGameLoaded && gCampaignRoster.campaign->usePlanetInv )
      return true;
   return false;
}


}  // namespace SimGui

// Adds the source record's counts to the depot's availability counts: a component only
// when its registry entry's tier is within `tier`, a weapon only when its type's tech level is, every chassis count that is positive.
//@WRITTEN 0x004f0c48 addVehicleQuotaAtTier
static void addVehicleQuotaAtTier( const SaveGame::Inventory *source, Int32 tier )
{
   Int32 count;
   for( Int32 i = 0; i < 0x400; i++ )
   {
      count = source->m_componentQuota[ i ];
      if( count <= 0 )
         continue;
      SSComponent *component = findRegistryEntryByKey( i );
      if( !component || component->maxAgg > tier )
         continue;
      g_ssDepotAvailabilityRecord.m_componentQuota[ i ] += count;
   }
   for( Int32 i = 0; i < 0x100; i++ )
   {
      count = source->m_weaponQuota[ i ];
      if( count <= 0 )
         continue;
      SSWeaponTypeDefinition *definition = findGlobalTypeById( i );
      if( !definition || definition->techLevel > tier )
         continue;
      g_ssDepotAvailabilityRecord.m_weaponQuota[ i ] += count;
   }
   for( Int32 i = 0; i < 0x40; i++ )
   {
      count = source->m_chassisQuota[ i ];
      if( count > 0 )
         g_ssDepotAvailabilityRecord.m_chassisQuota[ i ] += count;
   }
}

namespace SimGui
{

//@WRITTEN 0x004f0cfc GuiVehCustController::countFilledSlotsOfPanel
void GuiVehCustController::countFilledSlotsOfPanel()
{
   countFilledLoadoutSlots( m_selectedSlotVehicle );
}

//@WRITTEN 0x004f0d08 countFilledLoadoutSlots
void countFilledLoadoutSlots( Vehicle *vehicle )
{
   Int32 slotCount = vehicle->vehicleDefinition->mountPointDefinitions.size();
   for( Int32 i = 0; i < slotCount; i++ )
   {
      MountPoint *slot = vehicle->mountSlotAt( i );
      if( slot->code )
         g_ssDepotAvailabilityRecord.m_componentQuota[ slot->code ]++;
   }

   WeaponArray *weaponArray = vehicle->weaponArray;
   Int32 weaponCount = weaponArray->mounts.size();
   for( Int32 i = 0; i < weaponCount; i++ )
   {
      Weapon *weapon = weaponArray->mountedItem( i );
      if( weapon )
         g_ssDepotAvailabilityRecord.m_weaponQuota[ weapon->typeId ]++;
   }
   g_ssDepotAvailabilityRecord.m_chassisQuota[ vehicle->definitionId ]++;
}

//@WRITTEN 0x004f0da4 clearUnavailableLoadoutSlots
bool clearUnavailableLoadoutSlots( Vehicle *vehicle, SimManager *manager )
{
   bool cleared = false;
   Int32 slotCount = vehicle->vehicleDefinition->mountPointDefinitions.size();
   for( Int32 i = 0; i < slotCount; i++ )
   {
      MountPoint *slot = vehicle->mountSlotAt( i );
      if( slot->code )
      {
         if( g_ssDepotAvailabilityRecord.m_componentQuota[ slot->code ] > 0 )
            g_ssDepotAvailabilityRecord.m_componentQuota[ slot->code ]--;
         else
         {
            vehicle->setLoadoutSlotItem( i, 0 );
            cleared = true;
         }
      }
   }

   WeaponArray *weaponArray = vehicle->weaponArray;
   Int32 weaponCount = weaponArray->mounts.size();
   for( Int32 i = 0; i < weaponCount; i++ )
   {
      Weapon *weapon = weaponArray->mountedItem( i );
      if( weapon )
      {
         if( g_ssDepotAvailabilityRecord.m_weaponQuota[ weapon->typeId ] > 0 )
            g_ssDepotAvailabilityRecord.m_weaponQuota[ weapon->typeId ]--;
         else
         {
            Weapon *old = 0;
            weaponArray->putMountedItem( i, 0, &old );
            if( old )
               manager->deleteObject( old );
            cleared = true;
         }
      }
   }
   g_ssDepotAvailabilityRecord.m_chassisQuota[ vehicle->definitionId ]--;
   return cleared;
}

//@WRITTEN 0x004f0eb0 GuiVehCustController::showStatusDialog
void GuiVehCustController::showStatusDialog()
{
   if( clearUnavailableLoadoutSlots( m_selectedSlotVehicle, manager ) )
   {
      Console->setVariable( "Dlg::Status", SimTagDictionary::getString( IDSTR_UNAVAILABLE_STRIPPED ) );
      root->onMessage( 0, IDDLG_STATUS );
   }
}


}  // namespace SimGui

//@WRITTEN 0x004f0ef8 stripDisallowedLoadout
void stripDisallowedLoadout( SimManager *manager, Vehicle *vehicle, bool quiet )
{
   bool rejectedByMask = false;
   bool rejectedMissing = false;
   bool rejectedByTech = false;
   const UInt32 mode = vehicle->getLoadoutRestrictionMode();
   const Int32 slotCount = vehicle->vehicleDefinition->mountPointDefinitions.size();

   for( Int32 i = 0; i < slotCount; i++ )
   {
      MountPoint *slot = vehicle->mountSlotAt( i );
      if( slot->code )
      {
         SSComponent *entry = findRegistryEntryByKey( slot->code );
         if( ( entry->techMask & mode ) == 0 || entry->allowed == 0 ||
             ( gServerSettings.maxTechLevel != 0 && gServerSettings.maxTechLevel < entry->maxAgg ) )
         {
            vehicle->setLoadoutSlotItem( i, 0 );
            if( entry->allowed == 0 )
               rejectedMissing = true;
            else if( ( entry->techMask & mode ) == 0 )
               rejectedByMask = true;
            else
               rejectedByTech = true;
         }
      }
   }

   WeaponArray *weaponArray = vehicle->weaponArray;
   const Int32 weaponCount = weaponArray->mounts.size();
   for( Int32 i = 0; i < weaponCount; i++ )
   {
      Weapon *weapon = weaponArray->mountedItem( i );
      if( weapon )
      {
         SSWeaponTypeDefinition *type = weapon->typeDefinition;
         if( ( type->classMask & mode ) == 0 || type->allowed == 0 ||
             ( gServerSettings.maxTechLevel != 0 && gServerSettings.maxTechLevel < type->techLevel ) )
         {
            Weapon *old = 0;
            weaponArray->putMountedItem( i, 0, &old );
            if( old )
               manager->deleteObject( old );
            if( type->allowed == 0 )
               rejectedMissing = true;
            else if( ( type->classMask & mode ) == 0 )
               rejectedByMask = true;
            else
               rejectedByTech = true;
         }
      }
   }

   if( rejectedByMask && !quiet )
   {
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      if( canvas )
      {
         Console->setVariable( "Dlg::Status", SimTagDictionary::getString( IDSTR_TECH_UNAVAIL_STRIPPED ) );
         canvas->onMessage( 0, IDDLG_STATUS );
      }
   }
   if( rejectedMissing && !quiet )
   {
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      if( canvas )
      {
         Console->setVariable( "Dlg::Status", SimTagDictionary::getString( IDSTR_COMP_WEAPON_UNAVAIL_STRIPPED ) );
         canvas->onMessage( 0, IDDLG_STATUS );
      }
   }
   if( rejectedByTech && !quiet )
   {
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      if( canvas )
      {
         Console->setVariable( "Dlg::Status", SimTagDictionary::getString( IDSTR_TECH_STRIPPED ) );
         canvas->onMessage( 0, IDDLG_STATUS );
      }
   }
}

bool validateShellFileName( const char *name, SimGui::Canvas *canvas );

namespace SimGui
{

// Moves one use from `from` to `to` in the component-code table; code 0 is no component and is never counted.
//@WRITTEN 0x004f11b0 GuiVehCustController::moveSlotItemUseCount
void GuiVehCustController::moveSlotItemUseCount( Int32 from, Int32 to )
{
   if( from != to )
   {
      if( from )
         g_ssDepotAvailabilityRecord.m_componentQuota[ from ]--;
      if( to )
         g_ssDepotAvailabilityRecord.m_componentQuota[ to ]++;
   }
}

// The same move over the weapon-type table.
//@WRITTEN 0x004f11cc GuiVehCustController::moveWeaponTypeUseCount
void GuiVehCustController::moveWeaponTypeUseCount( Int32 from, Int32 to )
{
   if( from != to )
   {
      if( from )
         g_ssDepotAvailabilityRecord.m_weaponQuota[ from ]--;
      if( to )
         g_ssDepotAvailabilityRecord.m_weaponQuota[ to ]++;
   }
}

// Forgets every variable saveHudSensorPrefs / saveWeaponGroupPrefs wrote: the sensor pair, then for each of the four groups the
// selection, the mode and (not the fourth group) one flag per mount, then the current group.
//@WRITTEN 0x004f11e8 GuiVehCustController::removeHudPrefVariables
void GuiVehCustController::removeHudPrefVariables()
{
   char name[ 80 ];
   Console->removeVariable( SS_HUDPREF_SENSOR_ACTIVE );
   Console->removeVariable( SS_HUDPREF_SENSOR_RANGE );
   Int32 group = 0;
   do
   {
      sprintf( name, SS_HUDPREF_GROUP_SELECTED, group );
      Console->removeVariable( name );
      sprintf( name, SS_HUDPREF_GROUP_MODE, group );
      Console->removeVariable( name );
      if( group != GUI_VEHICLE_HUDPREF_GROUP_LAST )
         for( Int32 mount = 0; mount < GUI_VEHICLE_HUDPREF_WEAPON_COUNT; mount++ )
         {
            sprintf( name, SS_HUDPREF_GROUP_WEAPON, group, mount );
            Console->removeVariable( name );
         }
   } while( ++group <= GUI_VEHICLE_HUDPREF_GROUP_LAST );
   Console->removeVariable( SS_HUDPREF_CURRENT_GROUP );
}

// The campaign's availability counts: the current planet's inventory and the stash (at every tier) added, then each stored squad
// vehicle's parts taken back out, since they are in use.  The vehicle is only loaded to be read and is deleted again.
//@WRITTEN 0x004f1294 loadCurrentVehicleDef
void loadCurrentVehicleDef()
{
   g_ssDepotAvailabilityRecord.clearQuotas();
   SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
   SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
   addVehicleQuotaAtTier( planet, gCampaignRoster.campaign->techLevel );
   addVehicleQuotaAtTier( stash, GUI_VEHICLE_STASH_TECH_LEVEL );
   for( Int32 slot = 0; slot < GUI_VEHICLE_SQUAD_VEHICLE_COUNT; slot++ )
   {
      SSCampaignVehicleSnapshot &snapshot = gCampaignRoster.vehicles[ slot ];
      if( snapshot.length > 0 && snapshot.data )
      {
         Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot.length, snapshot.data ) );
         VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
         Int32 mountCount = definition->mountPointDefinitions.size();
         for( Int32 mount = 0; mount < mountCount; mount++ )
         {
            SSComponent *component = findRegistryEntryByKey( vehicle->mountState.mountCodes[ mount ] );
            if( component )
               g_ssDepotAvailabilityRecord.m_componentQuota[ component->key ]--;
         }
         SSMountTypeList types = vehicle->weaponArray->typeList;
         for( Int32 i = 0; i < types.bytes[ 0 ]; i++ )
         {
            Int32 id = types.bytes[ 1 + i ];
            if( id )
               g_ssDepotAvailabilityRecord.m_weaponQuota[ id ]--;
         }
         g_ssDepotAvailabilityRecord.m_chassisQuota[ vehicle->definitionId ]--;
         delete vehicle;
      }
   }
}

// The selected vehicle is forgotten when it is deleted behind the controller's back.
//@WRITTEN 0x004f13b8 GuiVehCustController::onDeleteNotify
void GuiVehCustController::onDeleteNotify( SimObject *object )
{
   if( object == m_selectedSlotVehicle )
      m_selectedSlotVehicle = 0;
   Parent::onDeleteNotify( object );
}

// Stores the vehicle under the typed name.  A failed store (fileStore returns the error code, 0 for Ok) puts the old file
// name back and raises the error dialog; a good one refreshes the name label.
//@WRITTEN 0x004f13d0 GuiVehCustController::saveVehicleDefinition
bool GuiVehCustController::saveVehicleDefinition( const char *name )
{
   char oldName[ 256 ];
   char path[ 256 ];
   Vehicle *vehicle = m_selectedSlotVehicle;
   if( !vehicle )
      return false;

   strcpy( oldName, getOrCreateVehicleFileName( vehicle ) );
   setVehicleFileName( m_selectedSlotVehicle, name );
   sprintf( path, "vehicles\\%s", getOrCreateVehicleFileName( m_selectedSlotVehicle ) );
   if( m_selectedSlotVehicle->fileStore( path, 0 ) )
   {
      if( hasVehExtension( oldName ) )
      {
         stripVehicleFileExtension( this, oldName );
         setVehicleFileName( m_selectedSlotVehicle, oldName );
      }
      else
         setVehicleFileName( m_selectedSlotVehicle, 0 );
      Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_COULD_NOT_SAVE_FILE ) );
      root->onMessage( 0, IDDLG_ERROR );
      return false;
   }
   updateDepotVehicleNameLabel( 0 );
   m_vehicleSaved = true;
   m_changed = true;
   return true;
}

//@WRITTEN 0x004f14f0 GuiVehCustController::setDepotVehicle
void GuiVehCustController::setDepotVehicle( const char *name )
{
   if( m_selectedSlotVehicle )
   {
      if( isCampaignProfileActive() )
         countFilledSlotsOfPanel();
      clearNotify( m_selectedSlotVehicle );
      manager->deleteObject( m_selectedSlotVehicle );
   }
   m_selectedSlotVehicle = 0;
   if( name )
   {
      if( isVehicleDefAvailable( m_selectedSlotVehicle, name, manager, m_serverLimitsActive ) )
      {
         refreshVehicleConfigDisplay();
         m_changed = true;
         return;
      }
      m_selectedSlotVehicle = loadVehicleDefinition( name, manager );
      if( m_selectedSlotVehicle )
      {
         m_selectedSlotVehicle->previewMode = 1;
         m_selectedSlotVehicle->displayOnly = 1;
         manager->addObject( m_selectedSlotVehicle );
         deleteNotify( m_selectedSlotVehicle );
         m_selectedSlotVehicle->saveWeaponGroupPrefs();
         if( isCampaignProfileActive() )
            showStatusDialog();
         if( root->getContentControl()->getTag() == IDGUI_WAIT_ROOM )
            stripDisallowedLoadout( manager, m_selectedSlotVehicle, false );
      }
   }

   {
      GuiVehicleView *view = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVCZ_VEH_DISPLAY ) );
      if( view )
         view->setPreviewObject( m_selectedSlotVehicle );
   }
   {
      GuiCompList *notify = dynamic_cast<GuiCompList *>( findControlWithTag( IDVCZ_COMP_LIST ) );
      if( notify && m_selectedSlotVehicle )
         notify->setNotifiedObject( m_selectedSlotVehicle );
   }
   refreshVehicleConfigDisplay();
   m_changed = true;
   updateDepotVehicleNameLabel( 0 );
   m_vehicleSaved = true;
}

//@WRITTEN 0x004f1688 updateDepotVehicleNameLabel
void GuiVehCustController::updateDepotVehicleNameLabel( char *text )
{
   TextWrap *textWrap = dynamic_cast<TextWrap *>( findControlWithTag( IDVCZ_TD_VEH_NAME ) );
   if( textWrap )
   {
      if( text )
         textWrap->setText( text );
      else if( !m_selectedSlotVehicle )
         textWrap->setText( "" );
      else
      {
         char buffer[ 256 ];
         strcpy( buffer, getOrCreateVehicleFileName( m_selectedSlotVehicle ) );
         stripVehicleFileExtension( this, buffer );
         textWrap->setText( buffer );
      }
   }
}

//@WRITTEN 0x004f173c GuiVehCustController::replaceSlotVehicleObject
void GuiVehCustController::replaceSlotVehicleObject( UInt32 size, void *data, bool flag )
{
   if( m_selectedSlotVehicle )
   {
      clearNotify( m_selectedSlotVehicle );
      manager->deleteObject( m_selectedSlotVehicle );
   }
   m_selectedSlotVehicle = 0;
   m_selectedSlotVehicle = static_cast<Vehicle *>( loadPersistentFromMemory( size, data ) );
   if( m_selectedSlotVehicle )
   {
      m_selectedSlotVehicle->previewMode = 1;
      m_selectedSlotVehicle->displayOnly = 1;
      manager->addObject( m_selectedSlotVehicle );
      deleteNotify( m_selectedSlotVehicle );
      m_selectedSlotVehicle->saveWeaponGroupPrefs();
      if( root->getContentControl()->getTag() == IDGUI_WAIT_ROOM )
         stripDisallowedLoadout( manager, m_selectedSlotVehicle, !flag );
   }

   if( flag || !controlIsNotEngineSlot() )
   {
      GuiVehicleView *view = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVCZ_VEH_DISPLAY ) );
      if( view )
         view->setPreviewObject( m_selectedSlotVehicle );
   }

   {
      GuiCompList *notify = dynamic_cast<GuiCompList *>( findControlWithTag( IDVCZ_COMP_LIST ) );
      if( notify && m_selectedSlotVehicle )
         notify->setNotifiedObject( m_selectedSlotVehicle );
   }
   refreshVehicleConfigDisplay();
   if( flag )
      m_changed = true;
   updateDepotVehicleNameLabel( 0 );
   m_vehicleSaved = true;
}

// The campaign test is nested (`if( active ) { if( quota == 0 && ... ) }`); that nesting changes the
// register weights the way a `(void) campaignOnly;` would.
//@WRITTEN 0x004f18b0 isVehicleDefAvailable
bool isVehicleDefAvailable( Vehicle *current, const char *name, SimManager *manager, bool campaignOnly )
{
   if( !isCampaignProfileActive() && !campaignOnly )
      return false;

   Vehicle *vehicle = loadVehicleDefinition( name, manager );
   if( !vehicle )
      return true;

   if( isCampaignProfileActive() )
   {
      if( g_ssDepotAvailabilityRecord.m_chassisQuota[ vehicle->definitionId ] == 0 &&
          ( !current || current->definitionId != vehicle->definitionId ) )
      {
         delete vehicle;
         return true;
      }
   }

   if( campaignOnly )
   {
      VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
      if( !definition->allowed || ( gServerSettings.maxTechLevel && gServerSettings.maxTechLevel < definition->techLevel ) )
      {
         delete vehicle;
         return true;
      }
   }
   delete vehicle;
   return false;
}

//@WRITTEN 0x004f1988 GuiVehCustController::refreshVehicleStatBars
void GuiVehCustController::refreshVehicleStatBars( bool show )
{
   setUpdate();
   m_showStatBars = show;
   GuiStatusDisp *combatBar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_SD_TEAM_MASS ) );
   if( combatBar )
   {
      combatBar->setVisible( show );
      combatBar->setStatBarValue( 1, m_massThreshold );
   }
   GuiStatusDisp *massBar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_SD_TEAM_COMBAT_VALUE ) );
   if( massBar )
   {
      massBar->setVisible( show );
      massBar->setStatBarValue( 1, m_combatValueThreshold );
   }
   if( m_showStatBars )
      resetPlayerListState();
   updateVehicleStatsDisplay();
}

// The x87 control word is set (chop, exceptions masked) by the ML routine, the totals cleared, and every other player
// on the local player's team with a stored vehicle adds that vehicle's combat value and mass.  Each vehicle is loaded from the player's
// persisted blob and deleted again.
//@WRITTEN 0x004f1a64 GuiVehCustController::resetPlayerListState
void GuiVehCustController::resetPlayerListState()
{
   m_fpuSetControlState( 0x0f7f );
   PlayerManager *pm = getPlayerManager( manager );
   if( !pm )
      return;
   m_combatValue = 0;
   m_mass = 0;
   PlayerRep *me = pm->findEntryById( manager->getId() );
   if( !me )
      return;

   Vector<PlayerRep *> &reps = pm->playerReps;
   for( int i = 0; i < reps.size(); i++ )
   {
      PlayerRep *rep = reps[ i ];
      if( me->id != rep->id && me->team == rep->team )
      {
         if( rep->vehicleBlobSize != 0 && rep->vehicleBlob != 0 )
         {
            Vehicle *loaded = static_cast<Vehicle *>(
                                          loadPersistentFromMemory( rep->vehicleBlobSize, rep->vehicleBlob ) );
            if( loaded )
            {
               m_combatValue += loaded->totalCombatValue;
               m_mass += loaded->totalMass;
               delete loaded;
            }
         }
      }
   }
}

//@WRITTEN 0x004f1b78 GuiVehCustController::refreshVehicleConfigDisplay
void GuiVehCustController::refreshVehicleConfigDisplay()
{
   setUpdate();
   Point2I rowPosition( GUI_VEHICLE_ROW_LEFT_OFFSET, m_vehicleRowTopOffset + GUI_VEHICLE_ROW_TOP_OFFSET );

   bool refreshEnabled = gCampaignRoster.saveGameLoaded
      || root->getContentControl()->getTag() != IDGUI_WAIT_ROOM
      || !gServerSettings.vehicleReserialise;

   Int32 mountCount = m_selectedSlotVehicle ? m_selectedSlotVehicle->vehicleDefinition->mountPointDefinitions.size() : 0;
   Int32 fallbackIndex;
   GuiButton *text;
   Int32 tag;
   for( tag = IDVCZ_VEH_BTN_SPECIAL_1, fallbackIndex = 1; tag <= GUI_VEHICLE_COMPONENT_SLOT_LAST_TAG; ++tag )
   {
      text = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
      if( text )
      {
         const bool active = m_selectedSlotVehicle && tag - IDVCZ_VEH_BTN_SPECIAL_1 < mountCount;
         text->setVisible( active );
         text->active = active && refreshEnabled;
         text->position = rowPosition;
         if( active )
            rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
         if( m_selectedSlotVehicle && active )
         {
            MountPoint *slot = mountSlot( m_selectedSlotVehicle, tag - IDVCZ_VEH_BTN_SPECIAL_1 );
            Int32 descTag = slot->describeSingleMountedType();
            const char *name = SimTagDictionary::getString( manager, descTag );
            if( !name )
            {
               const char *format = SimTagDictionary::getString( manager, IDSTR_V_SPECIAL );
               char rowName[ 80 ];
               sprintf( rowName, format, fallbackIndex++ );
               text->setText( rowName );
            }
            else
               text->setText( name );

            SSComponent *component = findRegistryEntryByKey( slot->code );
            const char *componentName = SimTagDictionary::getString( manager, IDSTR_ADN_NONE );
            if( component )
               componentName = SimTagDictionary::getString( manager, component->secondLabelTag );
            setGuiButtonSecondaryText( text, componentName );

            if( slot->desc )
            {
               switch( slot->desc->sizeClass )
               {
                  case MountSmall: setGuiButtonSizeDisplayName( text, "s" ); break;
                  case MountMedium: setGuiButtonSizeDisplayName( text, "m" ); break;
                  case MountLarge: setGuiButtonSizeDisplayName( text, "l" ); break;
                  case MountXLarge: setGuiButtonSizeDisplayName( text, "x" ); break;
               }
            }
         }
      }
   }

   WeaponArray *weapons = m_selectedSlotVehicle ? m_selectedSlotVehicle->weaponArray : 0;
   Int32 weaponCount = weapons ? weapons->mounts.size() : 0;
   for( tag = IDVCZ_VEH_BTN_MOUNT_1; tag <= GUI_VEHICLE_WEAPON_SLOT_LAST_TAG; ++tag )
   {
      text = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
      if( text )
      {
         const bool active = m_selectedSlotVehicle && tag - IDVCZ_VEH_BTN_MOUNT_1 < weaponCount;
         text->setVisible( active );
         text->active = active && refreshEnabled;
         text->position = rowPosition;
         if( active )
            rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
         if( m_selectedSlotVehicle && active )
         {
            const char *name = SimTagDictionary::getString( manager, IDSTR_ADN_NONE );
            Weapon *weapon = weapons->mountedItem( tag - IDVCZ_VEH_BTN_MOUNT_1 );
            if( weapon )
            {
               SSWeaponTypeDefinition *type = findGlobalTypeById( weapon->typeId );
               if( type )
                  name = SimTagDictionary::getString( manager, type->longNameTag );
            }
            setGuiButtonSecondaryText( text, name );

            HardPoint *slot = weapons->mountAt( tag - IDVCZ_VEH_BTN_MOUNT_1 );
            Int32 size = slot->mount.descriptor->sizeClass;
            switch( size )
            {
               case MountSmall: setGuiButtonSizeDisplayName( text, "s" ); break;
               case MountMedium: setGuiButtonSizeDisplayName( text, "m" ); break;
               case MountLarge: setGuiButtonSizeDisplayName( text, "l" ); break;
               case MountXLarge: setGuiButtonSizeDisplayName( text, "x" ); break;
            }
         }
      }
   }

   text = dynamic_cast<GuiButton *>( findControlWithTag( IDVCZ_VEH_BTN_SKIN ) );
   if( text )
   {
      const bool active = m_selectedSlotVehicle != 0;
      text->setVisible( active );
      text->active = active && refreshEnabled;
      text->position = rowPosition;
      if( active )
         rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
      if( m_selectedSlotVehicle && active )
      {
         SSTargetQueryReply query;
         query.type = SS_QUERY_TARGET;
         query.teamMask = 0;
         query.definitionBase = 0;
         query.displayText = 0;
         m_selectedSlotVehicle->processQuery( &query );
         char display[ 256 ];
         ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
         if( shape->shapeHasTextureOverride() )
         {
            char material[ 256 ];
            shape->shapeCopyWildcardTextureName( material );
            if( strnicmp( material, GUI_VEHICLE_SKIN_RESOURCE_PREFIX,
                          GUI_VEHICLE_SKIN_RESOURCE_PREFIX_LENGTH ) == 0 )
               strcpy( display, material + GUI_VEHICLE_SKIN_RESOURCE_PREFIX_LENGTH );
            else
               strcpy( display, material );
         }
         else
            strcpy( display, SimTagDictionary::getString( manager, IDSTR_DEFAULT ) );
         setGuiButtonSecondaryText( text, display );
      }
   }

   // handleVehicleDepotAction maps this button to the weapon-group matrix page.
   text = dynamic_cast<GuiButton *>( findControlWithTag( IDVCZ_VEH_BTN_FIRING_CHAINS ) );
   if( text )
   {
      const bool active = m_selectedSlotVehicle != 0;
      text->setVisible( active );
      text->active = active && refreshEnabled;
      text->position = rowPosition;
      if( active )
         rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
   }

   text = dynamic_cast<GuiButton *>( findControlWithTag( IDVCZ_VEH_BTN_SAVE ) );
   if( text )
      text->active = m_selectedSlotVehicle && refreshEnabled;

   text = dynamic_cast<GuiButton *>( findControlWithTag( IDVCZ_VEH_BTN_LOAD ) );
   if( text )
      text->active = true;

   updateVehicleStatsDisplay();
}

#define GUI_DEPOT_SPEED_DISPLAY_SCALE 3.6f

//@WRITTEN 0x004f22d8 GuiVehCustController::updateVehicleStatsDisplay
void GuiVehCustController::updateVehicleStatsDisplay()
{
   m_fpuSetControlState( 0x0f7f );

   GuiVehicleView *view = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVCZ_VEH_DISPLAY ) );
   Vehicle *vehicle = static_cast<Vehicle *>( view->previewObject );
   GuiStatusDisp *bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_MAX_TECH_LEVEL ) );
   if( bar )
   {
      bar->setStatBarValueImmediate( 0, vehicle ? vehicle->techLevel : 0 );
      bar->setStatBarValueImmediate( 1, m_techLevel );
   }

   bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_TD_TOP_ACCER ) );
   if( bar )
   {
      bar->setStatBarValue( 0, vehicle ? vehicle->subsystemRates.accelerationAt(
                                            vehicle->subsystemRates.energyValue() > vehicle->vehicleDefinition->maxSpeed
                                            ? vehicle->vehicleDefinition->maxSpeed
                                            : vehicle->subsystemRates.energyValue() )
                                       : 0.0f );
      bar->setStatBarValue( 1, vehicle ? vehicle->vehicleDefinition->maxPosAcceleration : 0.0f );
   }

   bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_TOTAL_MASS ) );
   if( bar )
   {
      bar->setStatBarValue( 0, vehicle ? vehicle->totalMass : 0.0f );
      if( vehicle )
      {
         // The mass shown is capped at the server limit through the controller's inline, which takes it by value.
         bar->setStatBarValue( 1, m_massLimit > 0.1f ? limitMass( ssVehicleDefRecord( vehicle->definitionId )->maxMass )
                                                     : ssVehicleDefRecord( vehicle->definitionId )->maxMass );
      }
      else
         bar->setStatBarValue( 1, 0.0f );
   }

   bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_TOTAL_COMBATVALUE ) );
   if( bar )
   {
      bar->setStatBarValue( 0, vehicle ? vehicle->totalCombatValue : 0.0f );
      bar->setStatBarValue( 1, m_combatValueLimit );
   }

   bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_TD_TOP_SPEED ) );
   if( bar )
   {
      float shown = 0.0f;
      float maximum = 0.0f;
      if( vehicle )
      {
         shown = vehicle->subsystemRates.energyValue() > vehicle->vehicleDefinition->maxSpeed
                 ? vehicle->vehicleDefinition->maxSpeed
                 : vehicle->subsystemRates.energyValue();
         maximum = vehicle->vehicleDefinition->maxSpeed;
         shown *= GUI_DEPOT_SPEED_DISPLAY_SCALE;
         maximum *= GUI_DEPOT_SPEED_DISPLAY_SCALE;
      }
      bar->setStatBarValue( 0, shown );
      bar->setStatBarValue( 1, maximum );
   }

   bar = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_COMP_TD_ENERGY_DEMAND ) );
   if( bar )
   {
      bar->setStatBarValue( 0, vehicle ? vehicle->energyExtraSum() : 0.0f );
      bar->setStatBarValue( 1, vehicle ? ( vehicle->reactorState.type ? vehicle->reactorState.type->outputRate : 0.0f ) : 0.0f );
   }

   if( m_showStatBars )
   {
      GuiStatusDisp *teamMass = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_SD_TEAM_MASS ) );
      if( teamMass )
         teamMass->setStatBarValue( 0, ( vehicle ? vehicle->totalMass : 0.0f ) + m_mass );
      GuiStatusDisp *teamCombat = dynamic_cast<GuiStatusDisp *>( findControlWithTag( IDSTR_SD_TEAM_COMBAT_VALUE ) );
      if( teamCombat )
         teamCombat->setStatBarValue( 0, ( vehicle ? vehicle->totalCombatValue : 0.0f ) + m_combatValue );
   }

   TextWrap *warning = dynamic_cast<TextWrap *>( findControlWithTag( IDVCZ_VEH_ERROR ) );
   if( warning )
   {
      const char *text = 0;
      if( vehicle )
      {
         text = vehicle->statsWarningTag( (float) m_techLevel,
                                           m_massLimit,
                                           m_combatValueLimit );
         if( !text && m_showStatBars )
            text = vehicle->addStatsWarningTag( m_massThreshold,
                                                 m_mass,
                                                 m_combatValueThreshold,
                                                 m_combatValue );
      }
      warning->setText( text ? text : "" );
   }
}

// Previews the named vehicle in the depot's view (the selected one when no name), as a campaign (.veh) or free (.fvh) file by the
// recruit tab's state, then refreshes the name label and the stats.
//@WRITTEN 0x004f2978 GuiVehCustController::setDepotPreviewVehicle
void GuiVehCustController::setDepotPreviewVehicle( const char *name )
{
   char buffer[ 256 ];
   GuiVehicleView *view = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVCZ_VEH_DISPLAY ) );
   if( !name )
      view->setPreviewObject( m_selectedSlotVehicle );
   else
   {
      GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( findControlWithTag( IDSTR_CUST_VEH ) );
      if( tab && tab->m_selected )
         sprintf( buffer, "%s.veh", name );
      else
         sprintf( buffer, "%s.fvh", name );
      view->setPreviewFromVehicleName( buffer );
   }
   updateDepotVehicleNameLabel( (char *) name );
   updateVehicleStatsDisplay();
}

// Records the page and shows exactly that one of the depot's five pages (0x22560 slot page, 0x22556 engine page, 0x22574 save page,
// page, 0x2259d weapon-group page), then rebuilds the tab order and the stats.
//@WRITTEN 0x004f2a54 GuiVehCustController::showVehicleDepotPage
void GuiVehCustController::showVehicleDepotPage( Int32 pageTag )
{
   m_selectedDepotPageTag = pageTag;
   Control *page = findControlWithTag( IDVCZ_COMP_WINDOW );
   if( page )
      page->setBranchVisible( pageTag == IDVCZ_COMP_WINDOW );
   page = findControlWithTag( IDVCZ_VEH_PANEL );
   if( page )
      page->setVisible( pageTag == IDVCZ_VEH_PANEL );
   page = findControlWithTag( IDVCZ_SAVE_PANEL );
   if( page )
      page->setVisible( pageTag == IDVCZ_SAVE_PANEL );
   page = findControlWithTag( IDVCZ_LOAD_PANEL );
   if( page )
      page->setVisible( pageTag == IDVCZ_LOAD_PANEL );
   page = findControlWithTag( IDVCZ_FIRE_CHAIN_PANEL );
   if( page )
      page->setVisible( pageTag == IDVCZ_FIRE_CHAIN_PANEL );
   if( root )
      root->rebuildTabList();
   updateVehicleStatsDisplay();
}

// The current depot page is not the engine page.
//@WRITTEN 0x004f2b2c GuiVehCustController::controlIsNotEngineSlot
bool GuiVehCustController::controlIsNotEngineSlot()
{
   return m_selectedDepotPageTag != IDVCZ_VEH_PANEL;
}

// The name ends in ".veh" (a campaign vehicle rather than a ".fvh" free one).
//@WRITTEN 0x004f2b40 GuiVehCustController::hasVehExtension
bool GuiVehCustController::hasVehExtension( const char *name )
{
   Int32 length = strlen( name );
   if( length < 4 )
      return false;
   if( stricmp( length - 4 + name, ".veh" ) == 0 )
      return true;
   return false;
}

//@WRITTEN 0x004f2b74 stripVehicleFileExtension
void stripVehicleFileExtension( GuiVehCustController *, char *name )
{
   Int32 length = strlen( name );
   if( length >= 4 )
   {
      if( stricmp( length - 4 + name, ".veh" ) == 0 )
         name[ length - 4 ] = 0;
      else if( stricmp( length - 4 + name, ".fvh" ) == 0 )
         name[ length - 4 ] = 0;
   }
}

//@WRITTEN 0x004f2bc0 getFileNameFromPath
void getFileNameFromPath( char *path )
{
   char *separator = strrchr( path, '\\' );
   if( separator && separator != path )
      strcpy( path, separator + 1 );
}

//@WRITTEN 0x004f2c00 GuiVehCustController::populateVehicleList
void GuiVehCustController::populateVehicleList( bool filterCampaign )
{
   GuiTextList *list = dynamic_cast<GuiTextList *>( findControlWithTag( IDVCZ_LOAD_LIST ) );
   if( list )
   {
      list->clearEntries();
      bool listAll = !( filterCampaign && !gCampaignRoster.saveGameLoaded &&
                        root->getContentControl()->getTag() == IDGUI_WAIT_ROOM && gServerSettings.vehicleReserialise );
      if( listAll )
      {
         char *resourcePattern = filterCampaign ? (char *) "*.veh" : (char *) "*.fvh";
         char *diskPattern = filterCampaign ? (char *) "vehicles\\*.veh" : (char *) "vehicles\\*.fvh";
         char name[ 256 ];
         FindMatch match( resourcePattern, 256 );
         ResourceManager *resources = SimResource::get( manager );
         resources->findMatches( &match );
         for( Int32 i = 0; i < match.numMatches(); i++ )
         {
            strcpy( name, match.matchList[ i ] );
            getFileNameFromPath( name );
            if( !isVehicleDefAvailable( m_selectedSlotVehicle, name, manager, m_serverLimitsActive ) )
            {
               stripVehicleFileExtension( this, name );
               if( name[ 0 ] )
                  list->addEntryBack( name );
            }
         }

         WIN32_FIND_DATA data;
         HANDLE find = FindFirstFile( diskPattern, &data );
         if( find != INVALID_HANDLE_VALUE )
         {
            do
            {
               strcpy( name, data.cFileName );
               getFileNameFromPath( name );
               if( !isVehicleDefAvailable( m_selectedSlotVehicle, name, manager, m_serverLimitsActive ) )
               {
                  stripVehicleFileExtension( this, name );
                  if( name[ 0 ] )
                     list->addEntryBack( name );
               }
            } while( FindNextFile( find, &data ) );
            FindClose( find );
         }

         list->sortListEntries();
         Int32 selected = 0;
         if( m_selectedSlotVehicle )
         {
            strcpy( name, getOrCreateVehicleFileName( m_selectedSlotVehicle ) );
            stripVehicleFileExtension( this, name );
            selected = list->findEntry( name );
            if( selected < 0 )
               selected = 0;
         }
         list->setSelectedIndex( selected );
      }

      SimpleText *button = dynamic_cast<SimpleText *>( findControlWithTag( IDVCZ_LOAD_BTN_LOAD ) );
      if( button )
         button->active = list->getNumEntries() != 0;
      button = dynamic_cast<SimpleText *>( findControlWithTag( IDVCZ_LOAD_BTN_DELETE ) );
      if( button )
         button->active = filterCampaign && list->getNumEntries() != 0;
   }
}

// Deletes the selected saved vehicle's file and its row, selects the neighbouring row, and enables the LOAD and delete buttons
// only while rows remain.
//@WRITTEN 0x004f2f4c GuiVehCustController::deleteSelectedVehicle
void GuiVehCustController::deleteSelectedVehicle()
{
   char path[ 512 ];
   SimpleText *button;
   Int32 row;
   GuiTextList *files = dynamic_cast<GuiTextList *>( findControlWithTag( IDVCZ_LOAD_LIST ) );
   if( !files )
      return;
   sprintf( path, GUI_VEHICLE_FILE_FORMAT, files->getSelectedText() );
   row = files->getSelectedIndex();
   DeleteFile( path );
   files->removeSelectedListRow();
   if( row >= files->getNumEntries() )
      row = files->getNumEntries() - 1;
   files->setSelectedIndex( row );
   onMessage( 0, IDVCZ_LOAD_LIST );
   button = dynamic_cast<SimpleText *>( findControlWithTag( IDVCZ_LOAD_BTN_LOAD ) );
   if( button )
      button->active = files->getNumEntries() != 0;
   button = dynamic_cast<SimpleText *>( findControlWithTag( IDVCZ_LOAD_BTN_DELETE ) );
   if( button )
      button->active = files->getNumEntries() != 0;
   SimGame::get()->setDefaultSearchPath( Console->getVariable( GUI_VEHICLE_SEARCH_PATH_VARIABLE ), 0 );
}

// Fills the save page's name field from the selected vehicle's file name (blank without one) and re-reads it.
//@WRITTEN 0x004f30a8 GuiVehCustController::updateDepotVehicleNameField
void GuiVehCustController::updateDepotVehicleNameField()
{
   char name[ 256 ];
   GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( findControlWithTag( IDVCZ_SAVE_EDIT ) );
   if( edit )
   {
      Vehicle *vehicle = m_selectedSlotVehicle;
      if( vehicle )
      {
         strcpy( name, getOrCreateVehicleFileName( vehicle ) );
         stripVehicleFileExtension( this, name );
         edit->setText( name );
      }
      else
         edit->setText( "" );
      readDepotNameField();
   }
}

// The save button is live only while the name field holds something besides blanks.
//@WRITTEN 0x004f3158 GuiVehCustController::readDepotNameField
void GuiVehCustController::readDepotNameField()
{
   GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( findControlWithTag( IDVCZ_SAVE_EDIT ) );
   char name[ 81 ] = "";
   if( edit )
      edit->getText( name );
   char *text = name;
   while( *text && isspace( *text ) )
      text++;
   SimpleText *save = dynamic_cast<SimpleText *>( findControlWithTag( IDVCZ_SAVE_BTN_SAVE ) );
   if( save )
      save->active = *text != 0;
   setUpdate();
}

//@WRITTEN 0x004f3214 GuiVehCustController::refreshVehicleListAndNotify
void GuiVehCustController::refreshVehicleListAndNotify()
{
   populateVehicleList( false );
   onMessage( this, IDVCZ_LOAD_BTN_LOAD );
}

// The string copy the skin-name store inlines: a fresh array holding the text, or null for no text.
static inline char *duplicateString( const char *text )
{
   if( !text )
      return 0;
   return strcpy( new char[ strlen( text ) + 1 ], text );
}

// The 0x492 query the weapon array answers: put `item` on `mount`, the displaced item comes back.
class SSPutMountedItemQuery : public SimQuery
{
public:
   Int32      mount;
   SimObject *item;
   SimObject *displaced;
};

// The Responder::onMessage override.  The depot's buttons, the vehicle list, the
// save page and the slot pages all arrive here by tag.  Every tag falls through to setUpdate and the Responder's onMessage, except the ones that
// return early (and one that returns a different value when the typed name is not a valid file name).
//@WRITTEN 0x004f3234 GuiVehCustController::onMessage
DWORD GuiVehCustController::onMessage( SimObject *sender, DWORD msg )
{
   GuiCompList *list = dynamic_cast<GuiCompList *>( findControlWithTag( IDVCZ_COMP_LIST ) );
   GuiTitleWin *title = dynamic_cast<GuiTitleWin *>( findControlWithTag( IDVCZ_COMP_WINDOW ) );
   switch( msg )
   {
      case IDSTR_ALL_CLEAR:
         setDepotVehicle( 0 );
         break;
      case IDSTR_CUST_VEH:
         populateVehicleList( true );
         break;
      case IDSTR_FACTORY_VEH:
         populateVehicleList( false );
         break;
      case IDVCZ_VEH_BTN_LOAD:
      {
         Int32 tabTag = IDSTR_FACTORY_VEH;
         showVehicleDepotPage( IDVCZ_LOAD_PANEL );
         if( m_selectedSlotVehicle && hasVehExtension( getOrCreateVehicleFileName( m_selectedSlotVehicle ) ) )
            tabTag = IDSTR_CUST_VEH;
         GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( findControlWithTag( tabTag ) );
         if( tab && tab->active )
            tab->onAction();
         break;
      }
      case IDVCZ_VEH_BTN_SAVE:
         showVehicleDepotPage( IDVCZ_SAVE_PANEL );
         updateDepotVehicleNameField();
         break;
      case IDVCZ_LOAD_BTN_CANCEL:
         setDepotPreviewVehicle( 0 );
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         break;
      case IDVCZ_LOAD_BTN_DELETE:
         Console->setVariable( "$Dlg::Confirm", SimTagDictionary::getString( IDSTR_CONFIRM_DELETE_VEH ) );
         onMessage( 0, IDDLG_CONFIRM );
         return 0;
      case IDVCZ_LOAD_LIST:
      {
         GuiTextList *vehicleList = dynamic_cast<GuiTextList *>( findControlWithTag( IDVCZ_LOAD_LIST ) );
         if( vehicleList )
            setDepotPreviewVehicle( vehicleList->getSelectedText() );
         break;
      }
      case IDVCZ_LOAD_BTN_LOAD:
      {
         char buffer[ 256 ];
         GuiTextList *vehicleList = dynamic_cast<GuiTextList *>( findControlWithTag( IDVCZ_LOAD_LIST ) );
         if( vehicleList )
         {
            if( vehicleList->getSelectedText() )
            {
               GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( findControlWithTag( IDSTR_CUST_VEH ) );
               if( tab && tab->m_selected )
                  sprintf( buffer, "%s.veh", vehicleList->getSelectedText() );
               else
                  sprintf( buffer, "%s.fvh", vehicleList->getSelectedText() );
               setDepotVehicle( buffer );
            }
            else
               setDepotVehicle( 0 );
         }
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         m_changed = true;
         break;
      }
      case IDVCZ_SAVE_BTN_SAVE:
      {
         GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( findControlWithTag( IDVCZ_SAVE_EDIT ) );
         char name[ 81 ] = "";
         if( edit )
         {
            edit->getText( name );
            if( !validateShellFileName( name, root ) )
               return msg;
            if( saveVehicleDefinition( name ) )
               showVehicleDepotPage( IDVCZ_VEH_PANEL );
         }
         break;
      }
      case IDVCZ_SAVE_BTN_CANCEL:
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         refreshVehicleConfigDisplay();
         break;
      case IDVCZ_COMP_INSTALL:
         m_changed = true;
         m_vehicleSaved = false;
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         if( isCampaignProfileActive() && !list->m_availabilityGate )
         {
            switch( list->m_slotIndex )
            {
               case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
               {
                  Int32 oldCode = 0;
                  MountPoint *record = m_selectedSlotVehicle->mountSlotAt( list->m_slotIndex );
                  if( record )
                     oldCode = record->code;
                  moveSlotItemUseCount( oldCode, m_selectedItemCode );
                  break;
               }
               case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
               {
                  Int32 oldType = 0;
                  WeaponArray *weapons = m_selectedSlotVehicle->weaponArray;
                  Weapon *weapon = weapons->mountedItem( list->m_slotIndex - SlotMount1 );
                  if( weapon )
                     oldType = weapon->typeId;
                  moveWeaponTypeUseCount( oldType, m_selectedItemCode );
                  break;
               }
            }
         }
         refreshVehicleConfigDisplay();
         break;
      case IDVCZ_SAVE_EDIT:
         readDepotNameField();
         break;
      case IDVCZ_VEH_BTN_FIRING_CHAINS:
      {
         GuiFireChainController *matrix = dynamic_cast<GuiFireChainController *>( findControlWithTag( IDFCC_CONTROLLER ) );
         if( matrix )
            matrix->bindVehicleToWeaponGroupMatrix( m_selectedSlotVehicle );
         showVehicleDepotPage( IDVCZ_FIRE_CHAIN_PANEL );
         break;
      }
      case IDFCC_BTN_ACCEPT:
      {
         GuiFireChainController *matrix = dynamic_cast<GuiFireChainController *>( findControlWithTag( IDFCC_CONTROLLER ) );
         if( matrix )
         {
            matrix->applyWeaponGroupMatrixFromUi();
            if( m_selectedSlotVehicle )
               m_selectedSlotVehicle->saveWeaponGroupPrefs();
         }
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         m_changed = true;
         m_vehicleSaved = false;
         break;
      }
      case IDFCC_BTN_CANCEL:
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         break;
      case IDVCZ_VEH_BTN_SPECIAL_1: case IDVCZ_VEH_BTN_SPECIAL_2: case IDVCZ_VEH_BTN_SPECIAL_3: case IDVCZ_VEH_BTN_SPECIAL_4:
      case IDVCZ_VEH_BTN_SPECIAL_5: case IDVCZ_VEH_BTN_SPECIAL_6: case IDVCZ_VEH_BTN_SPECIAL_7: case IDVCZ_VEH_BTN_SPECIAL_8:
      {
         showVehicleDepotPage( IDVCZ_COMP_WINDOW );
         MountPoint *record = m_selectedSlotVehicle->mountSlotAt( msg - IDVCZ_VEH_BTN_SPECIAL_1 );
         m_selectedItemCode = record->code;
         const char *label = "";
         GuiButton *button = dynamic_cast<GuiButton *>( findControlWithTag( msg ) );
         if( button )
            label = button->getText();
         char caption[ 256 ];
         strcpy( caption, label );
         strcat( caption, " " );
         switch( record->desc->sizeClass )
         {
            case MountSmall:
               strcat( caption, SimTagDictionary::getString( IDSTR_SMALL ) );
               break;
            case MountMedium:
               strcat( caption, SimTagDictionary::getString( IDSTR_MEDIUM ) );
               break;
            case MountLarge:
               strcat( caption, SimTagDictionary::getString( IDSTR_LARGE ) );
               break;
            case MountXLarge:
               strcat( caption, SimTagDictionary::getString( IDSTR_XLARGE ) );
               break;
         }
         title->setText( caption );
         if( isCampaignProfileActive() )
            list->m_availability = &g_ssDepotAvailabilityRecord;
         else
            list->m_availability = 0;
         list->populateSlotIconChoices( m_techLevel, msg - IDVCZ_VEH_BTN_SPECIAL_1, m_selectedItemCode, 0 );
         break;
      }
      case IDVCZ_VEH_BTN_SKIN:
      {
         showVehicleDepotPage( IDVCZ_COMP_WINDOW );
         SSTargetQueryReply query;
         query.type = SS_QUERY_TARGET;
         query.teamMask = 0;
         query.definitionBase = 0;
         query.displayText = 0;
         m_selectedSlotVehicle->processQuery( &query );
         ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
         if( m_skinName )
            delete [] m_skinName;
         if( shape->shapeHasTextureOverride() )
         {
            char material[ 256 ];
            shape->shapeCopyWildcardTextureName( material );
            m_skinName = duplicateString( material );
         }
         title->setText( SimTagDictionary::getString( manager, IDSTR_V_SKIN ) );
         list->populateSlotIconChoices( m_techLevel, SlotSkinPage, 0, 0 );
         break;
      }
      case IDVCZ_VEH_BTN_MOUNT_1: case IDVCZ_VEH_BTN_MOUNT_2: case IDVCZ_VEH_BTN_MOUNT_3:
      case IDVCZ_VEH_BTN_MOUNT_4: case IDVCZ_VEH_BTN_MOUNT_5: case IDVCZ_VEH_BTN_MOUNT_6:
      {
         Int32 mount = msg - IDVCZ_VEH_BTN_MOUNT_1;
         char caption[ 256 ];
         strcpy( caption, SimTagDictionary::getString( manager, mount + IDSTR_V_MOUNT_1 ) );
         strcat( caption, " " );
         WeaponArray *mountArray = m_selectedSlotVehicle->weaponArray;
         HardPoint *slot = mountArray->mountAt( mount );
         const HardPointDefinition *definition = slot->mount.descriptor;
         switch( definition->sizeClass )
         {
            case MountSmall:
               strcat( caption, SimTagDictionary::getString( IDSTR_SMALL ) );
               break;
            case MountMedium:
               strcat( caption, SimTagDictionary::getString( IDSTR_MEDIUM ) );
               break;
            case MountLarge:
               strcat( caption, SimTagDictionary::getString( IDSTR_LARGE ) );
               break;
            case MountXLarge:
               strcat( caption, SimTagDictionary::getString( IDSTR_XLARGE ) );
               break;
         }
         title->setText( caption );
         showVehicleLoadoutPage( mount );
         break;
      }
      case IDVCZ_COMP_CANCEL:
         switch( list->m_slotIndex )
         {
            case SlotSpecial1: case SlotSpecial2: case SlotSpecial3: case SlotSpecial4: case SlotSpecial5: case SlotSpecial6: case SlotSpecial7: case SlotSpecial8:
               if( isCampaignProfileActive() && list->m_availabilityGate )
               {
                  Int32 oldCode = 0;
                  MountPoint *record = m_selectedSlotVehicle->mountSlotAt( list->m_slotIndex );
                  if( record )
                     oldCode = record->code;
                  m_selectedSlotVehicle->setLoadoutSlotItem( list->m_slotIndex, m_selectedItemCode );
                  if( oldCode > 0 )
                     moveSlotItemUseCount( m_selectedItemCode, oldCode );
                  else
                     moveSlotItemUseCount( m_selectedItemCode, 0 );
               }
               else
                  m_selectedSlotVehicle->setLoadoutSlotItem( list->m_slotIndex, m_selectedItemCode );
               break;
            case SlotMount1: case SlotMount2: case SlotMount3: case SlotMount4: case SlotMount5: case SlotMount6:
            {
               SSPutMountedItemQuery query;
               query.type = 0x492;
               query.mount = list->m_slotIndex - SlotMount1;
               query.item = m_selectedItemCode ? new Weapon( m_selectedItemCode ) : 0;
               query.displaced = 0;
               if( query.item )
                  manager->addObject( query.item );
               m_selectedSlotVehicle->processQuery( &query );
               if( query.displaced )
                  manager->deleteObject( query.displaced );
               if( isCampaignProfileActive() && list->m_availabilityGate )
               {
                  if( query.displaced )
                  {
                     Int32 oldType = static_cast<Weapon *>( query.displaced )->typeId;
                     moveWeaponTypeUseCount( m_selectedItemCode, oldType );
                  }
                  else
                     moveWeaponTypeUseCount( m_selectedItemCode, 0 );
               }
               break;
            }
            case SlotSkinPage:
            {
               SSTargetQueryReply query;
               query.type = SS_QUERY_TARGET;
               query.teamMask = 0;
               query.definitionBase = 0;
               query.displayText = 0;
               m_selectedSlotVehicle->processQuery( &query );
               ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
               shape->loadSkinMaterials( m_skinName, SimResource::get( manager ) );
               break;
            }
         }
         showVehicleDepotPage( IDVCZ_VEH_PANEL );
         break;
   }
   setUpdate();
   return Responder::onMessage( sender, msg );
}

// Keeps the preview view shown while the controller is, and while the engine page is up points the view's overlay at the
// world position of the weapon mount whose slot button the mouse is over (nothing otherwise).
//@WRITTEN 0x004f3f58 GuiVehCustController::onPreRender
void GuiVehCustController::onPreRender()
{
   if( !m_selectedSlotVehicle )
      return;
   GuiVehicleView *view = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVCZ_VEH_DISPLAY ) );
   if( !view )
      return;
   if( isVisible() != m_previewViewVisible || m_previewViewStale )
   {
      view->setVisible( isVisible() );
      m_previewViewVisible = isVisible();
      m_previewViewStale = false;
   }
   // One variable: the engine page first, then (while that page is up) the control the mouse is over.
   Control *ctrl = findControlWithTag( IDVCZ_VEH_PANEL );
   if( !ctrl || !ctrl->isVisible() )
      view->setOverlayWorldPoint( 0 );
   else
   {
      ctrl = root->getMouseLockedControl();
      if( !ctrl )
         ctrl = root->getMouseControl();
      if( !ctrl )
         view->setOverlayWorldPoint( 0 );
      else
         switch( ctrl->getTag() )
         {
            case IDVCZ_VEH_BTN_MOUNT_1: case IDVCZ_VEH_BTN_MOUNT_1 + 1: case IDVCZ_VEH_BTN_MOUNT_1 + 2:
            case IDVCZ_VEH_BTN_MOUNT_1 + 3: case IDVCZ_VEH_BTN_MOUNT_1 + 4: case GUI_VEHICLE_WEAPON_SLOT_LAST_TAG:
            {
               WeaponArray *weaponArray = m_selectedSlotVehicle->weaponArray;
               Int32 mount = ctrl->getTag() - IDVCZ_VEH_BTN_MOUNT_1;
               if( weaponArray->mounts.size() >= mount + 1 )
               {
                  HardPoint *slot = weaponArray->mountAt( mount );
                  Point3F point;
                  point = slot->mount.getWorldTransform()->p;
                  view->setOverlayWorldPoint( &point );
               }
               break;
            }
            default:
               view->setOverlayWorldPoint( 0 );
               break;
         }
   }
}

// Opens the slot page on weapon mount `slot` of the selected vehicle (nothing more when the vehicle has fewer mounts): the mounted
// weapon's type id becomes the selected code and the icon list is rebuilt for that mount's hard point.
//@WRITTEN 0x004f40f4 GuiVehCustController::showVehicleLoadoutPage
void GuiVehCustController::showVehicleLoadoutPage( Int32 slot )
{
   static const Int32 weaponSlotKind[ 6 ] = { SlotMount1, SlotMount2, SlotMount3, SlotMount4, SlotMount5, SlotMount6 };
   showVehicleDepotPage( IDVCZ_COMP_WINDOW );
   WeaponArray *weaponArray = m_selectedSlotVehicle->weaponArray;
   if( weaponArray->mounts.size() >= slot + 1 )
   {
      HardPoint *mount = weaponArray->mountAt( slot );
      Weapon *weapon = mount->mount.shippedWeapon;
      GuiCompList *list = dynamic_cast<GuiCompList *>( findControlWithTag( IDVCZ_COMP_LIST ) );
      m_selectedItemCode = weapon ? weapon->typeId : 0;
      if( list )
      {
         if( isCampaignProfileActive() )
            list->m_availability = &g_ssDepotAvailabilityRecord;
         else
            list->m_availability = 0;
         list->populateSlotIconChoices( m_techLevel, weaponSlotKind[ slot ], m_selectedItemCode, mount->mount.descriptor );
      }
   }
}

//@WRITTEN 0x004f41d8 GuiVehCustController::restoreSlotVehicleFromEntry
void GuiVehCustController::restoreSlotVehicleFromEntry( Int32 playerId )
{
   if( gServerSettings.vehicleReserialise )
   {
      if( manager->getId() == playerId )
      {
         PlayerManager *pm = getPlayerManager( manager );
         PlayerRep *rep = pm->findEntryById( manager->getId() );
         replaceSlotVehicleObject( rep->vehicleBlobSize, rep->vehicleBlob, false );
      }
   }
}

// The selected vehicle's persistent bytes, new[]'d into *data with their length in *length; both stay zero without a vehicle.
//@WRITTEN 0x004f4250 GuiVehCustController::serializeSelectedVehicle
void GuiVehCustController::serializeSelectedVehicle( UInt8 **data, Int32 *length )
{
   *data = 0;
   *length = 0;
   if( m_selectedSlotVehicle )
      serializePersistentToMemory( m_selectedSlotVehicle, data, length );
}

//@WRITTEN 0x004f4270 GuiVehCustController::inspectRead
void GuiVehCustController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   char name[ 81 ];
   insp->read( IDITG_FONTNAME_TAG, name );
   insp->read( IDITG_FONTNAME_TAG, m_techLevel );
   insp->read( IDITG_FONTNAME_TAG, m_combatValueLimit );
   insp->read( IDITG_FONTNAME_TAG, m_vehicleRowSpacingAdjustment );
   insp->read( IDITG_FONTNAME_TAG, m_vehicleRowTopOffset );
   if( name[ 0 ] )
      setDepotVehicle( name );
   refreshVehicleConfigDisplay();
}

// The inspector fields, as inspectRead takes them: an empty vehicle name, the tech level, the combat value limit and the two
// row offsets.
//@WRITTEN 0x004f4344 GuiVehCustController::inspectWrite
void GuiVehCustController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   char name[ 81 ];
   name[ 0 ] = 0;
   insp->write( IDITG_FONTNAME_TAG, name );
   insp->write( IDITG_FONTNAME_TAG, m_techLevel );
   insp->write( IDITG_FONTNAME_TAG, m_combatValueLimit );
   insp->write( IDITG_FONTNAME_TAG, m_vehicleRowSpacingAdjustment );
   insp->write( IDITG_FONTNAME_TAG, m_vehicleRowTopOffset );
}

// The text of the first thing wrong with the selected vehicle: its stats against the limits, then a reactor, engine or
// computer mount point left empty.  Null when the vehicle is acceptable.
//@WRITTEN 0x004f4450 GuiVehCustController::buildVehicleStatText
const char *GuiVehCustController::buildVehicleStatText()
{
   const char *warning = m_selectedSlotVehicle->statsWarningTag( (float) m_techLevel, m_massLimit, m_combatValueLimit );
   if( warning )
      return warning;
   if( m_showStatBars )
      warning = m_selectedSlotVehicle->addStatsWarningTag( m_massThreshold, m_mass, m_combatValueThreshold, m_combatValue );
   if( warning )
      return warning;

   Int32 slotCount = m_selectedSlotVehicle->vehicleDefinition->mountPointDefinitions.size();
   for( Int32 i = 0; i < slotCount; i++ )
   {
      MountPoint *slot = m_selectedSlotVehicle->mountSlotAt( i );
      if( slot->desc->allowedComponentTypes == SS_MOUNTABLE_TYPE_REACTOR && slot->code == 0 )
         return SimTagDictionary::getString( IDSTR_MISSING_REACTOR );
      if( slot->desc->allowedComponentTypes == SS_MOUNTABLE_TYPE_ENGINE && slot->code == 0 )
         return SimTagDictionary::getString( IDSTR_MISSING_ENGINE );
      if( slot->desc->allowedComponentTypes == SS_MOUNTABLE_TYPE_COMPUTER && slot->code == 0 )
         return SimTagDictionary::getString( IDSTR_MISSING_COMPUTER );
   }
   return 0;
}

// The page tags 0x22560 / 0x22574 / 0x22588 are answered with the next page's message
// through slot 53.  With the flag set every GuiButton of the depot holder is switched off, otherwise the
// configuration display is refreshed.
//@WRITTEN 0x004f4560 GuiVehCustController::advanceVehicleDepotPage
void GuiVehCustController::advanceVehicleDepotPage( bool disabled )
{
   switch( m_selectedDepotPageTag )
   {
      case IDVCZ_COMP_WINDOW:
         onMessage( this, IDVCZ_COMP_CANCEL );
         break;
      case IDVCZ_SAVE_PANEL:
         onMessage( this, IDVCZ_SAVE_BTN_CANCEL );
         break;
      case IDVCZ_LOAD_PANEL:
         onMessage( this, IDVCZ_LOAD_BTN_CANCEL );
         break;
   }

   if( disabled )
   {
      Control *holder = findControlWithTag( IDVCZ_VEH_PANEL );
      for( SimSet::iterator it = holder->begin(); it != holder->end(); it++ )
      {
         GuiButton *button = dynamic_cast<GuiButton *>( *it );
         if( button )
         {
            button->active = false;
            button->setUpdate();
         }
      }
   }
   else
      refreshVehicleConfigDisplay();
}

// Nine zero dwords, the two row values, then the base.
//@WRITTEN 0x004f4628 GuiVehCustController::write
Persistent::Base::Error GuiVehCustController::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( m_vehicleRowTopOffset );
   sio.write( m_vehicleRowSpacingAdjustment );
   return Parent::write( sio, version, user );
}

// Reads and discards 11 leading values, then the base.
Persistent::Base::Error GuiVehCustController::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &m_vehicleRowTopOffset );
   sio.read( &m_vehicleRowSpacingAdjustment );

   return Parent::read( sio, version, user );
}


}  // namespace SimGui

