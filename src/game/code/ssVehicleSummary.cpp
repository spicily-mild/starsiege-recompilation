#include <grdFile.h>
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <ssVehicleClass.h>
#include <simGuiTextWrap.h>
#include <weaponArray.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui { const char *getOrCreateVehicleFileName( Vehicle *vehicle ); }

namespace SimGui
{


// The speed and mass the summary shows are rounded to one decimal: each value plus 0.05 is cut to tenths, and the last of the two decimals
// "%.2f" prints (the 0.005 keeps the cut tenth from printing as x.x9) is chopped off the text.
#define GUI_SUMMARY_ROUND_BIAS 0.05f
#define GUI_SUMMARY_TENTHS 10.0f
#define GUI_SUMMARY_PRINT_BIAS 0.005f
#define GUI_SUMMARY_SPEED_SCALE 3.6f

// The engine's rate (half the damage-scaled speedRate) the summary shows, nothing for an engine that is not fitted.
static inline float guiSummaryEngineSpeed( SSSubsystemRateRecord *rate )
{
   if( !rate->typeEntry )
      return 0.0f;
   return !rate->component ? 0.0 : ( rate->component->curHits * rate->invMaxHits + 1.0f ) * rate->speedRate * 0.5f;
}
//@WRITTEN 0x004dc96c GuiVehicleSummaryCtrl::GuiVehicleSummaryCtrl
GuiVehicleSummaryCtrl::GuiVehicleSummaryCtrl()
{
}

//@WRITTEN 0x004dc988 GuiVehicleSummaryCtrl::~GuiVehicleSummaryCtrl
GuiVehicleSummaryCtrl::~GuiVehicleSummaryCtrl()
{
}

//@WRITTEN 0x004dc9bc GuiVehicleSummaryCtrl::onWake
void GuiVehicleSummaryCtrl::onWake()
{
   nameText = dynamic_cast<TextWrap *>( findControlWithTag( IDVSC_CTRL_TEXT_NAME ) );
   speedText = dynamic_cast<SimpleText *>( findControlWithTag( IDVSC_CTRL_TEXT_SPEED ) );
   massText = dynamic_cast<SimpleText *>( findControlWithTag( IDVSC_CTRL_TEXT_MASS ) );
   vehicleView = dynamic_cast<GuiVehicleView *>( findControlWithTag( IDVSC_CTRL_VEH_ICON ) );
   vehicleView->autoRotateEnabled = false;
}

//@WRITTEN 0x004dcaa0 GuiVehicleSummaryCtrl::updateVehicleInfoText
void GuiVehicleSummaryCtrl::updateVehicleInfoText( Int32 squadSlot )
{
   SSCampaignVehicleSnapshot snapshot = gCampaignRoster.vehicles[ squadSlot ];
   float rounded;
   char text[ 256 ];
   char name[ 256 ];

   vehicleView->setPreviewFromPersistentData( snapshot.length, snapshot.data );
   Vehicle *vehicle = static_cast<Vehicle *>( vehicleView->previewObject );
   strcpy( name, getOrCreateVehicleFileName( vehicle ) );
   Int32 length = strlen( name );
   if( length > 4 )
   {
      if( !stricmp( name + length - 4, ".veh" ) )
         name[ length - 4 ] = '\0';
      else if( !stricmp( name + length - 4, ".fvh" ) )
         name[ length - 4 ] = '\0';
   }
   nameText->setText( name );

   rounded = (Int32) ( ( ( guiSummaryEngineSpeed( &vehicle->subsystemRates ) > vehicle->vehicleDefinition->maxSpeed
                           ? vehicle->vehicleDefinition->maxSpeed
                           : guiSummaryEngineSpeed( &vehicle->subsystemRates ) )
                         * GUI_SUMMARY_SPEED_SCALE + GUI_SUMMARY_ROUND_BIAS ) * GUI_SUMMARY_TENTHS ) * 0.1L;
   sprintf( text, "%.2f", rounded + GUI_SUMMARY_PRINT_BIAS );
   length = strlen( text );
   text[ length - 1 ] = '\0';
   speedText->setText( text );

   rounded = (Int32) ( ( vehicle->totalMass + GUI_SUMMARY_ROUND_BIAS ) * GUI_SUMMARY_TENTHS ) * 0.1L;
   sprintf( text, "%.2f", rounded + GUI_SUMMARY_PRINT_BIAS );
   length = strlen( text );
   text[ length - 1 ] = '\0';
   massText->setText( text );
}

}  // namespace SimGui
