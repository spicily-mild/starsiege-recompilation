#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <ssVehicleClass.h>
#include <ssConnectRequest.h>
#include <vehicleRenderImage.h>
#include <ssHercQuery.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

#define GUI_VEHICLE_VIEW_PREVIEW_TILT 0.27f
#define GUI_VEHICLE_VIEW_PREVIEW_HEADING 3.68f

namespace SimGui
{

//@ 0x004efef4
GuiVehicleView::GuiVehicleView()
{
   previewObject = 0;
   ownsPreviewObject = false;
}

//@WRITTEN 0x004eff20 GuiVehicleView::onRemove
void GuiVehicleView::onRemove()
{
   if( previewObject )
   {
      clearNotify( previewObject );
      if( ownsPreviewObject )
         manager->deleteObject( previewObject );
   }
   previewObject = 0;
   displayedShapeInstance = 0;
   Parent::onRemove();
}

//@WRITTEN 0x004eff68 GuiVehicleView::onDeleteNotify
void GuiVehicleView::onDeleteNotify( SimObject *object )
{
   if( object == previewObject )
   {
      previewObject = 0;
      displayedShapeInstance = 0;
   }
   Parent::onDeleteNotify( object );
}

// Loads the named vehicle definition as a preview-only object, adds it to the world and shows it.
//@WRITTEN 0x004eff88 GuiVehicleView::setPreviewFromVehicleName
void GuiVehicleView::setPreviewFromVehicleName( const char *name )
{
   Vehicle *vehicle = loadVehicleDefinition( name, manager );
   if( vehicle )
   {
      vehicle->previewMode = 1;
      vehicle->displayOnly = 1;
      manager->addObject( vehicle );
      setPreviewObject( vehicle );
      ownsPreviewObject = true;
   }
}

//@WRITTEN 0x004effc8 GuiVehicleView::setPreviewFromPersistentData
void GuiVehicleView::setPreviewFromPersistentData( UInt32 length, void *data )
{
   if( length && data )
   {
      Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( length, data ) );
      if( vehicle )
      {
         vehicle->previewMode = 1;
         vehicle->displayOnly = 1;
         manager->addObject( vehicle );
         setPreviewObject( vehicle );
         ownsPreviewObject = true;
      }
   }
}

//@WRITTEN 0x004f0010 GuiVehicleView::setPreviewObject
void GuiVehicleView::setPreviewObject( SimObject *object )
{
   if( previewObject )
   {
      clearNotify( previewObject );
      if( ownsPreviewObject )
         manager->deleteObject( previewObject );
   }
   ownsPreviewObject = false;
   displayedShapeInstance = 0;
   previewObject = object;
   if( !previewObject )
      return;

   deleteNotify( previewObject );
   SSTargetQueryReply query;
   query.type = SS_QUERY_TARGET;
   query.teamMask = 0;
   query.definitionBase = 0;
   query.displayText = 0;
   previewObject->processQuery( &query );
   displayedShapeInstance = static_cast<ESShapeInstance *>( query.shapeInstance );
   if( displayedShapeInstance )
   {
      static_cast<TS::ShapeInstance *>( displayedShapeInstance )->setDetailLevel( 0 );
      TS::ShapeInstance::Thread *thread = query.animationThread;
      if( thread )
      {
         thread->SetSequence( 0, 0.0f, true );
         thread->SetPosition( 0.0f );
      }
      static_cast<ESShapeInstance *>( displayedShapeInstance )->commitDetailLevelAndUpdate();

      VehicleRenderImage *image = static_cast<Vehicle *>( previewObject )->clientRenderImage;
      if( image )
      {
         if( !image->animationNodeIndicesByDetail.empty() )
            displayedShapeInstance->findPreviewAnimationCelKey( image->animationNodeIndicesByDetail.first(),
                                                                image->previewAnimationSequenceIndex, 0.0f );
         if( !image->additionalAnimationNodeIndicesByDetail.empty() )
            displayedShapeInstance->findPreviewAnimationCelKey( image->additionalAnimationNodeIndicesByDetail.first(),
                                                                image->previewAnimationSequenceIndex, 0.0f );
      }

      cameraTilt = GUI_VEHICLE_VIEW_PREVIEW_TILT;
      cameraHeading = GUI_VEHICLE_VIEW_PREVIEW_HEADING;
      displayedShapeCenter = displayedShapeInstance->getShape().fCenter;
      rotationActive = true;
      previewClockTime = manager->getCurrentTime();
   }
}

}  // namespace SimGui
