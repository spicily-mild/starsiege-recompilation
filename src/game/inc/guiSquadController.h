#ifndef _SSGUISQUADCONTROLLER_H_
#define _SSGUISQUADCONTROLLER_H_

//
// guiSquadController.h -- SimGui::GuiSquadController ('GCsm', sizeof 0x1c0,
// constructor, destructor (implicit), getClass), the controller of the single-player main screen SPMain.gui.
//
// The screen shows the player and up to three squad mates, each as a head (a GuiHeadAnimate, IDSMC_PLAYER_HEAD, IDSMC_SQUAD_MATE_n_HEAD) and a vehicle
// icon (a GuiVehIcon).  Choosing a head or an icon puts the matching summary panel on the right (IDSMC_*_CONTROL holds a pilot's or vehicle's panels, the
// IDSMC_*_MFD controls are the pages inside) and the controller's m_selectedSlot says whose it is.  The buttons exchange or dismiss the squad mate, send
// the player to the recruit screen or the vehicle depot, or discard the vehicle.  The roster it edits is gCampaignRoster: pilots[] and vehicles[].
//
// Read and write are Control's.
//

#include "simGuiCtrl.h"
#include "ssGuiSummaryControls.h"
#include "ssTags.h"

namespace SimGui
{


#define SQUAD_SLOT_COUNT_VISIBLE     3          // the squad mate heads that can be active
#define SQUAD_ICON_COUNT             4          // the vehicle icons
#define SQUAD_DETAIL_PANEL_COUNT     4
#define SQUAD_VEHICLE_PANEL_COUNT    7
#define SQUAD_SHOW_PANEL_COUNT       8          // setVisible's list


class GuiSquadController : public Control
{
   typedef Control Parent;

public:
   Int32 m_pilotsToChoose;       // the pilots that can still be recruited into the squad (resolveListVehicleDef); not set by the constructor
   Int32 m_vehiclesToChoose;     // the depot vehicles not yet in the squad (resolveCachedVehicleDef); not set by the constructor
   Int32 m_selectedSlot;         // the squad slot whose pages are showing (0 the player, 1..3 the squad mates; the vehicle icons pick theirs too)
   Int32 m_vehicleStock;         // the depot vehicles counted before the squad's own are taken off
   Int32 m_pilotCount;           // the most squad mates seen so far, or the eligible pilots (onWake)

   GuiSquadController();
   bool onAdd();
   void onRemove();
   void onWake();
   void setVisible( bool visState );
   void onPreRender();
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   DWORD onMessage( SimObject *sender, DWORD msg );            // Responder (through the thunk)

   void resolveCachedVehicleDef();
   void resolveListVehicleDef();
   void showOnlySelectedDetailPanel( DWORD tag );
   void showOnlySelectedVehiclePanel( DWORD tag );
   void populateVehicleDetailPanel();
   void dismissSelectedSquadMate();
   void bindSquadSlotHelpTags();
   void cacheControlsByTag();
   void updateDiscardVehicleButton();

   DECLARE_PERSISTENT( GuiSquadController );
};


}  // namespace SimGui

#endif
