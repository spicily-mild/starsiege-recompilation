//
// hostDelegate.h -- SimGui::HostDelegate, the host-game setup screen's delegate (ssHostDelegate.cpp).
//
#ifndef _HOSTDELEGATE_H_
#define _HOSTDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class HostDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   Canvas *m_canvas;

   // The codes setHostErrorMessage takes: the host screen field that failed validation (the IDSTR_INVALID_ text it shows).
   enum HostError
   {
      HostErrorNoConnectType = 1,
      HostErrorUdpPort = 2,
      HostErrorIpxPort = 3,
      HostErrorMaxPlayer = 4,
      HostErrorFragLimit = 5,
      HostErrorTimeLimit = 6,
      HostErrorTechLevelLimit = 7,
      HostErrorCombatValueLimit = 8,
      HostErrorMassLimit = 9,
      HostErrorTeamCombatValueLimit = 10,
      HostErrorTeamMassLimit = 11,
      HostErrorNumTeamAllowed = 12,
      HostErrorNumVehiclesAllowed = 13,
      HostErrorNoMission = 14,
      HostErrorNumWeaponsAllowed = 15,
      HostErrorNumReactorsAllowed = 16,
      HostErrorNumEnginesAllowed = 17,
      HostErrorNumComputersAllowed = 18,
      HostErrorSpawnLimitInput = 19,
      HostErrorCombatLessThanPlayer = 20,
      HostErrorMassLessThanPlayer = 21
   };
   // The filter buttons of the vehicle, weapon-type and component lists.
   enum VehicleFilter
   {
      VehicleFilterClear = 0,
      VehicleFilterTanks = 1,
      VehicleFilterHercs = 2,
      VehicleFilterCybrid = 3,
      VehicleFilterHuman = 4
   };
   enum TypeFilter
   {
      TypeFilterClear = 0,
      TypeFilterCommon = 1,
      TypeFilterHuman = 2,
      TypeFilterCybrid = 3,
      TypeFilterAlien = 4,
      TypeFilterAmmo = 5,
      TypeFilterEnergy = 6,
      TypeFilterTargetLocking = 7
   };
   enum RegistryFilter
   {
      RegistryFilterClear = 0,
      RegistryFilterCommon = 1,
      RegistryFilterHuman = 2,
      RegistryFilterCybrid = 3,
      RegistryFilterAlien = 4
   };

   HostDelegate();
   DECLARE_PERSISTENT( HostDelegate );
   bool onAdd();
   Int32 onDialogPop( Control *dialog, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );

   void focusControlByTagIfEnabled( DWORD tag );
   void setupWaitRoomCallbacks();
   void populateMissionList();
   void clearMissionCyclingVars();                // (no member state: a __stdcall-shaped body)
   void populateVehicleList();
   void populateWeaponTypeList();
   void buildHostScreenControls();
   void loadTeamAllowSettings();
   void populateTransportList();
   void updateMissionPreview();
   void loadTeamDisableSettings();
   void reloadServerPrefs( bool refresh );
   void refreshHostVehicleList();
   void refreshHostTypeList();
   void refreshHostRegistryList();

   // The screen's other members, in address order.
   DWORD firstVisibleControlMessage();
   void selectExclusiveTabByTag( DWORD tag );
   void saveServerGameRules();
   void applyActionToVehicleListRows( Int32 action );
   void refreshTypeListForScreen( Int32 screen );
   void applyActionToRegistryListRows( Int32 action );
   void populateGameTypeList();
   void setDefaultMissionOptions();
   void exportServerPrefs();
   bool getSelectedMissionName();
   void setTransportActivation();
   void saveTeamAllowSettings();
   void setHostErrorMessage( Int32 code );
   bool tryParseLong( const char *text, long *value );
   bool isStringAllWhitespace( const char *text );
};

}  // namespace SimGui

#endif
