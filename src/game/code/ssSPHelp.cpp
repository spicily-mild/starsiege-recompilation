#include <ssGuiSummaryControls.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

namespace SimGui
{


//------------------------------------------------------------------------------------------------
// re-wrapped to the text and re-centred on the rectangle it had when it was bound.
//------------------------------------------------------------------------------------------------

//@WRITTEN 0x004e4598 GuiSPHelpCtrl::GuiSPHelpCtrl
GuiSPHelpCtrl::GuiSPHelpCtrl()
{
   mHelpTag = 0;
   helpText = NULL;
   textCtrl = NULL;
}

//@WRITTEN 0x004e45cc GuiSPHelpCtrl::~GuiSPHelpCtrl
GuiSPHelpCtrl::~GuiSPHelpCtrl()
{
}

//@WRITTEN 0x004e4600 GuiSPHelpCtrl::setHelpTag
void GuiSPHelpCtrl::setHelpTag( Int32 helpTag, float, bool )
{
   if( helpTag == mHelpTag )
      return;
   mHelpTag = helpTag;
   helpText = SimTagDictionary::getString( manager, helpTag );
   if( !textCtrl )
      return;
   textCtrl->setUpdate();
   textCtrl->formatControlString( helpText, textCtrl->extent.x );
   if( helpText )
   {
      textCtrl->resize( Point2I( textPos.x, ( textExt.y - textCtrl->getHeight() ) / 2 + textPos.y - 5 ),
                        Point2I( textExt.x, textCtrl->getHeight() ) );   // slot 32
   }
   textCtrl->setUpdate();
}

// Binds the text control and remembers where it is.  Called by the campaign screen's
// and the HUD's builders.
//@WRITTEN 0x004e46f0 GuiSPHelpCtrl::setTextControl
void GuiSPHelpCtrl::setTextControl( TextFormat *ctrl )
{
   textCtrl  = ctrl;
   textPos = ctrl->position;
   textExt = ctrl->extent;
}

}  // namespace SimGui
