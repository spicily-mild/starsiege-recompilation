//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------


#include "simGuiDelegate.h"

namespace SimGui
{

int DelegateLinkFlag = 0;

//@WRITTEN 0x005cbebc Delegate::preRender
void Delegate::preRender()
{
   return;
}

//@WRITTEN 0x005cbec0 Delegate::onLoseDelegation
void Delegate::onLoseDelegation()
{
   return;  
}  
 
//@WRITTEN 0x005cbec4 Delegate::onGainDelegation
void Delegate::onGainDelegation()
{
   return;
} 

//@WRITTEN 0x005cbec8 Delegate::onRegainTopDelegation
void Delegate::onRegainTopDelegation()
{
   return;
}  

//@WRITTEN 0x005cbecc Delegate::onDialogPush
void Delegate::onDialogPush(Control *oldTopControl, Control *dialogControl, Int32 message)
{
   oldTopControl;
   dialogControl;
   message;
}

//@WRITTEN 0x005cbed4 Delegate::onDialogPop
Int32 Delegate::onDialogPop(Control *dialog, Int32 message)
{
   dialog;
   message;
   return 0;
}
 
//@WRITTEN 0x005cbed8 Delegate::onNewContentControl
void Delegate::onNewContentControl(Control *, Control *) 
{
   return;   
}   

};
