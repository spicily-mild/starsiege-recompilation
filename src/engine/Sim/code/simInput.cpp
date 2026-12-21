//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------


#include <console.h>
#include <SimInputDevice.h>
#include <SimInput.h>


IMPLEMENT_PERSISTENT_TAG(SimInputEvent, FOURCC('S','I','E','V'));


//---------------------------------------------------------------------------
Persistent::Base::Error SimInputEvent::read(StreamIO &sio, int version, int user)
{
   if (SimEvent::read(sio, version, user) != Ok) return(ReadError);
   if (!sio.read(&deviceType))   return(ReadError);
   if (!sio.read(&deviceInst))   return(ReadError);
   if (!sio.read(&objType))      return(ReadError);
   if (!sio.read(&objInst))      return(ReadError);
   if (!sio.read(&action))       return(ReadError);
   if (!sio.read(&ascii))        return(ReadError);
   if (!sio.read(&modifier))     return(ReadError);
   if (!sio.read(&fValue))       return(ReadError);

   return(Ok);
}

//---------------------------------------------------------------------------
Persistent::Base::Error SimInputEvent::write(StreamIO &sio, int version, int user)
{
   if (SimEvent::write(sio, version, user) != Ok) return(WriteError);
   if (!sio.write(deviceType))    return(WriteError);
   if (!sio.write(deviceInst))    return(WriteError);
   if (!sio.write(objType))       return(WriteError);
   if (!sio.write(objInst))       return(WriteError);
   if (!sio.write(action))        return(WriteError);
   if (!sio.write(ascii))         return(WriteError);
   if (!sio.write(modifier))      return(WriteError);
   if (!sio.write(fValue))        return(WriteError);

   return Ok;
}


//------------------------------------------------------------------------------
SimInputConsumerSet::SimInputConsumerSet():
   SimSet( false )
{
   id = SimInputConsumerSetId;
   attached = false;
   sorted   = false;
   setStable(true);
}   


//------------------------------------------------------------------------------
SimObject* SimInputConsumerSet::addObject(SimObject* obj)
{
   Parent::addObject(obj);
   sorted = false;
   return ( obj );
}


//------------------------------------------------------------------------------
bool SimInputConsumerSet::processEvent(const SimEvent *event)
{
   switch (event->type)
   {
      onEvent(SimInputEvent);
      onEvent(Sim3DMouseEvent);
   }
   return (Parent::processEvent(event));
}   

//------------------------------------------------------------------------------
bool SimInputConsumerSet::onSim3DMouseEvent(const Sim3DMouseEvent* event)
{
   for (iterator ptr = begin(); ptr != end(); ptr++)
      // first consumer to process it (ie return true) we stop.
      if ( (*ptr)->processEvent( event ) )   
         break;
   return (true);
}   


//------------------------------------------------------------------------------
bool SimInputConsumerSet::onSimInputEvent(const SimInputEvent *event)
{
   sort();   
   for (iterator ptr = begin(); ptr != end(); ptr++)
      // first consumer to process it (ie return true) we stop.
      if ( (*ptr)->processEvent( event ) )   
         break;
   return (true);
}   


//------------------------------------------------------------------------------
int SimInputConsumerSet::getPriority(SimObject *object)
{
   SimInputPriorityQuery query;
   object->processQuery(&query);
   return (query.priority);
}   


//------------------------------------------------------------------------------
void SimInputConsumerSet::sort()
{
   if (sorted) return;

   // I don't like that I have to query inside the sort but this does not 
   // happen very frequently

   // simple (STABLE) insertion sort by decending order
   int i,j;
   iterator obj = begin();
   for (j=0, i=1; i < size(); j=i, i++)
   {
      for(; j >= 0 && getPriority(obj[j]) < getPriority(obj[j+1]); j-- )
      {
         // swap
         SimObject *tmp = obj[j];
         obj[j]   = obj[j+1];
         obj[j+1] = tmp;
      }
   }
   sorted = true;
}   




//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// SimInputConsumerSet: id 0x18, the four pointers and modifierKeys cleared, stable set.  No
// simActionHandler member in the object.
//@WRITTEN 0x0059e130 SimInputManager::SimInputManager
SimInputManager::SimInputManager()
{
   id = SimInputManagerId;
   fnDirectInputCreate = NULL;
   pDirectInput = NULL;
   hDll         = NULL;
   consumer     = NULL;
   modifierKeys = 0;
   setStable(true);
}


//------------------------------------------------------------------------------
//@WRITTEN 0x0059e168 SimInputManager::~SimInputManager
SimInputManager::~SimInputManager()
{
   close();
}   


//------------------------------------------------------------------------------
bool SimInputManager::open()
{
   close();
   hDll = LoadLibrary("dInput.dll");
   if ( hDll )
   {
      fnDirectInputCreate = (FN_DirectInputCreate)GetProcAddress( hDll, "DirectInputCreateA");
      if ( fnDirectInputCreate )
      {
         if (fnDirectInputCreate( GetModuleHandle(NULL), 0x500, &pDirectInput, NULL ) == DI_OK)
         {
            SimInputDevice::isDX5 = true;
            enumerate();
            return (true);
         }
         if (fnDirectInputCreate( GetModuleHandle(NULL), 0x300, &pDirectInput, NULL ) == DI_OK)
         {
            SimInputDevice::isDX5 = false;
            enumerate();
            return (true);
         }
      }
   }
   close();
   return ( false );
   
}   


//------------------------------------------------------------------------------
void SimInputManager::close()
{
   // loop through all Devices now and delete then
   release();

   iterator ptr = begin();
   while( ptr != end() )
   {
      SimInputDevice *dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr) 
      {
         removeObject( dptr );                           // remove from this set
         if ( dptr->getManager() )                     // remove from manager
            dptr->getManager()->unregisterObject( dptr );
         delete dptr;
         ptr = begin();
      }
      else
         ptr++;
   }

   if ( pDirectInput ) 
   {
      pDirectInput->Release();
      pDirectInput = NULL;
   }

   if ( hDll ) 
   {
      fnDirectInputCreate = NULL;
      FreeLibrary( hDll );
      hDll = NULL;
   }
}   



//------------------------------------------------------------------------------
BOOL CALLBACK SimInputManager::EnumDevicesProc( const DIDEVICEINSTANCE *pddi, LPVOID pvRef )
{
   SimInputManager *parent = (SimInputManager*)pvRef;
   SimInputDevice *device  = new SimInputDevice(pddi);
   parent->addObject( device );
   if (!device->open())
   {
      parent->removeObject(device);
      delete device;
   }
   return (DIENUM_CONTINUE);
}   



//------------------------------------------------------------------------------
void SimInputManager::enumerate()
{
   if (pDirectInput)  
   {
      SimInputDevice::init();
      pDirectInput->EnumDevices(DIDEVTYPE_MOUSE, EnumDevicesProc, this, DIEDFL_ATTACHEDONLY);
      pDirectInput->EnumDevices(DIDEVTYPE_KEYBOARD, EnumDevicesProc, this, DIEDFL_ATTACHEDONLY);
      pDirectInput->EnumDevices(DIDEVTYPE_JOYSTICK, EnumDevicesProc, this, DIEDFL_ATTACHEDONLY);
   }
}   


//------------------------------------------------------------------------------
void SimInputManager::capture()
{
   SimInputDevice *dptr;
   for (iterator ptr = begin(); ptr != end(); ptr++)
   {
      dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr) dptr->capture();
   }
}   


//------------------------------------------------------------------------------
void SimInputManager::release()
{
   SimInputDevice *dptr;
   for (iterator ptr = begin(); ptr != end(); ptr++)
   {
      dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr) dptr->release();
   }
}   


//------------------------------------------------------------------------------
void SimInputManager::activate(BYTE deviceType, BYTE deviceInst)
{
   SimInputDevice *dptr;
   for (iterator ptr = begin(); ptr != end(); ptr++)
   {
      dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr && 
         ((deviceType == SI_ANY) || (dptr->getDeviceType() == deviceType)) && 
         ((deviceInst == SI_ANY) || (dptr->getDeviceInst() == deviceInst)) )
      {
         dptr->activate();
      }
   }
}   


//------------------------------------------------------------------------------
void SimInputManager::deactivate(BYTE deviceType, BYTE deviceInst)
{
   SimInputDevice *dptr;
   for (iterator ptr = begin(); ptr != end(); ptr++)
   {
      dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr && 
         ((deviceType == SI_ANY) || (dptr->getDeviceType() == deviceType)) && 
         ((deviceInst == SI_ANY) || (dptr->getDeviceInst() == deviceInst)) )
      {
         dptr->deactivate();
      }
   }
}   


//------------------------------------------------------------------------------

bool SimInputManager::onAdd()
{
   if(!Parent::onAdd())
      return false;
   addToSet(SimFrameEndNotifySetId);
   capture();

   return true;
}

//@WRITTEN 0x0059e56c SimInputManager::processEvent
bool SimInputManager::processEvent(const SimEvent *event)
{
   switch (event->type)
   {
      onEvent(SimInputEvent);
      onEvent(SimInputActivateEvent);
   
      //--------------------------------------
      case SimFrameEndNotifyEventType:
         process();
         return (true);

      //--------------------------------------
      // the keyboard focus was lost... reset the modifier keys
      case SimMessageEventType:
         modifierKeys = 0;
         return (true);
      default:
         return Parent::processEvent(event);
   }
}   


//------------------------------------------------------------------------------
void SimInputManager::onDeleteNotify(SimObject *object)
{
   if ( object == consumer)
      consumer = NULL;
   Parent::onDeleteNotify(object);
}   

//------------------------------------------------------------------------------
void SimInputManager::onRemove()
{
   release();
   Parent::onRemove();
}   


//------------------------------------------------------------------------------
// Zero-filled: the 120 `defineKey` console calls at start-up fill it (SimInputPlugin::consoleCallback), so
// the table holds no literals here.
DIKCode DIKCodeList[DIK_LAST+1] = { { 0, 0, 0 } };   // initialised (zero): the original table sits in _DATA, between the event tag and the pool

static int altHeldEventCount = 0;

//------------------------------------------------------------------------------
// Modifier tracking, the ALT-held event count, modifier/ascii stamping and the consumer hand-off.  No
// action-handler break routing (a Tribes addition; SimActionHandler keeps its own makeList).
//@WRITTEN 0x0059e5cc SimInputManager::onSimInputEvent
bool SimInputManager::onSimInputEvent(const SimInputEvent *ev)
{
   // we need to be able to modify this event
   SimInputEvent *event = const_cast<SimInputEvent*>(ev);
   bool modKey = false;
   
   // if key event produced by the default keyboard record the modifier key states
   if (event->deviceType == SI_KEYBOARD && event->deviceInst == 0)   
   {
      if (event->action == SI_MAKE)
         switch (event->objInst)
         {
            case DIK_LSHIFT:     modifierKeys |= SI_LSHIFT; modKey = true; break; 
            case DIK_RSHIFT:     modifierKeys |= SI_RSHIFT; modKey = true; break;
            case DIK_LCONTROL:   modifierKeys |= SI_LCTRL; modKey = true; break;
            case DIK_RCONTROL:   modifierKeys |= SI_RCTRL; modKey = true; break;
            case DIK_LMENU:      modifierKeys |= SI_LALT; modKey = true; break;
            case DIK_RMENU:      modifierKeys |= SI_RALT; modKey = true; break;
         }
      else   
         switch (event->objInst)
         {
            case DIK_LSHIFT:     modifierKeys &= ~SI_LSHIFT; modKey = true; break; 
            case DIK_RSHIFT:     modifierKeys &= ~SI_RSHIFT; modKey = true; break;
            case DIK_LCONTROL:   modifierKeys &= ~SI_LCTRL; modKey = true; break;
            case DIK_RCONTROL:   modifierKeys &= ~SI_RCTRL; modKey = true; break;
            case DIK_LMENU:      modifierKeys &= ~SI_LALT; modKey = true; break;
            case DIK_RMENU:      modifierKeys &= ~SI_RALT; modKey = true; break;
         }
   }

   // Every keyboard event (any instance) counts while an ALT bit is set; on the 11th the ALT bits are
   // dropped and the count restarts (a stuck-ALT release).  The count is an initialised int.
   if (event->deviceType == SI_KEYBOARD)
   {
      if (modifierKeys & SI_ALT)
         altHeldEventCount++;
      else
         altHeldEventCount = 0;
      if (altHeldEventCount >= 11)
      {
         modifierKeys &= ~SI_ALT;
         altHeldEventCount = 0;
      }
   }

   //if (event->deviceType == SI_KEYBOARD && event->objType == SI_KEY && !modKey )
   if (!modKey )
      event->modifier = modifierKeys;
   else
      event->modifier = 0;

   // if a keystroke generate ascii character if one exists
   if (event->objType == SI_KEY)
      event->ascii = getAscii(event->objInst, modifierKeys);

   if (!consumer)
   {
      consumer = manager->findObject(SimInputConsumerSetId);
      if (consumer)
         consumer->deleteNotify( this );
   }

   if (consumer)
      consumer->processEvent( event );

   return (true);
}   


//------------------------------------------------------------------------------
bool SimInputManager::onSimInputActivateEvent(const SimInputActivateEvent *event)
{
   if (event->activate)
      activate(event->deviceType, event->deviceInst);
   else
      deactivate(event->deviceType, event->deviceInst);
   return (true);
}   


//------------------------------------------------------------------------------
void SimInputManager::process()
{
   SimInputDevice *dptr;
   for (iterator ptr = begin(); ptr != end(); ptr++)
   {
      dptr = dynamic_cast<SimInputDevice*>(*ptr);
      if (dptr) dptr->process();
   }
}   





//------------------------------------------------------------------------------
BYTE SimInputManager::getAscii(BYTE dik, BYTE mod)
{
   if (dik > DIK_LAST) return (0);
   if (mod & SI_SHIFT)
      return DIKCodeList[dik].upper;
   return DIKCodeList[dik].lower;
}   

//------------------------------------------------------------------------------
BYTE SimInputManager::getDIK_CODE(const char *str)
{
   for (int i=0; i<DIK_LAST; i++)
   {
      if (DIKCodeList[i].name && 
          stricmp(DIKCodeList[i].name, str) == 0)
         return (i);
   }
   return (0);
}   

//------------------------------------------------------------------------------
BYTE SimInputManager::getDIK_CODE(const char c)
{
   for (int i=0; i<DIK_LAST; i++)
   {
      if (DIKCodeList[i].lower == c || DIKCodeList[i].upper == c)
         return (i);
   }
   return (0);
}   

//------------------------------------------------------------------------------
const DIKCode* SimInputManager::getDIK_STRUCT(BYTE dik)
{
   if (dik > DIK_LAST) return (0);
   return &DIKCodeList[dik];
}   


#if SI_DEBUG
//------------------------------------------------------------------------------
char* _echoResult(HRESULT r, const char *pre)
{
   char *s;
   switch (r)
   {
      case DI_OK: s = NULL; break;
      case DI_POLLEDDEVICE:      s= "DI_POLLEDDEVICE: The device is a polled device."; break;
      case DI_DOWNLOADSKIPPED:   s = "DI_DOWNLOADSKIPPED: effect down load skipped"; break;
      case DI_EFFECTRESTARTED:   s = "DI_EFFECTRESTARTED: effect needs to be restarted"; break;
      case DIERR_OLDDIRECTINPUTVERSION:  s = "DIERR_OLDDIRECTINPUTVERSION: The application requires a newer version of DirectInput."; break;     
      case DIERR_BETADIRECTINPUTVERSION: s = "DIERR_BETADIRECTINPUTVERSION: The application was written for an unsupported prerelease version if dinput."; break;
      case DIERR_BADDRIVERVER:   s = "DIERR_BADDRIVERVER: incompatible driver version or incomplete driver components"; break;              
      case DIERR_DEVICENOTREG:   s = "DIERR_DEVICENOTREG: not registered"; break;
      //case DIERR_NOTFOUND:     s = "DIERR_NOTFOUND: The requested object does not exist."; break;                  
      case DIERR_OBJECTNOTFOUND: s = "DIERR_OBJECTNOTFOUND: The requested object does not exist."; break;            
      case DIERR_INVALIDPARAM:   s = "DIERR_INVALIDPARAM: An invalid parameter was passed"; break;
      case DIERR_NOINTERFACE:    s = "DIERR_NOINTERFACE: interface is not supported by the object"; break;
      case DIERR_GENERIC:        s = "DIERR_GENERIC: An undetermined error occured"; break;
      case DIERR_OUTOFMEMORY:    s = "DIERR_OUTOFMEMORY: couldn't allocate sufficient memory"; break;
      case DIERR_UNSUPPORTED:    s = "DIERR_UNSUPPORTED: function called is not supported at this time"; break;
      case DIERR_NOTINITIALIZED: s = "DIERR_NOTINITIALIZED: This object has not been initialized"; break;
      case DIERR_ALREADYINITIALIZED:   s = "DIERR_ALREADYINITIALIZED: This object is already initialized"; break;
      case DIERR_NOAGGREGATION:  s = "DIERR_NOAGGREGATION: This object does not support aggregation"; break;
      case DIERR_INPUTLOST:      s = "DIERR_INPUTLOST: Access to the device has been lost"; break;
      case DIERR_ACQUIRED:       s = "DIERR_ACQUIRED: operation cannot be performed while the device is acquired."; break;
      case DIERR_NOTACQUIRED:    s = "DIERR_NOTACQUIRED: operation cannot be performed unless the device is acquired"; break;
      case DIERR_HANDLEEXISTS:   s = "DIERR_HANDLEEXISTS: specified property cannot be changed"; break;
      case E_PENDING:            s = "E_PENDING: Data is not yet available."; break;
      case DIERR_INSUFFICIENTPRIVS:    s = "DIERR_INSUFFICIENTPRIVS: user does not have sufficient privileges"; break;
      case DIERR_DEVICEFULL:     s = "DIERR_DEVICEFULL: The device is full."; break;
      case DIERR_MOREDATA:       s = "DIERR_MOREDATA: Not all the requested information fit into the buffer"; break;
      case DIERR_NOTDOWNLOADED:  s = "DIERR_NOTDOWNLOADED: The effect is not downloaded."; break;
      case DIERR_HASEFFECTS:     s = "DIERR_HASEFFECTS: cannot be reinitialized because there are still effects attached"; break;
      case DIERR_NOTEXCLUSIVEACQUIRED: s = "DIERR_NOTEXCLUSIVEACQUIRED: device is not acquired in DISCL_EXCLUSIVE mode."; break;
      case DIERR_INCOMPLETEEFFECT:     s = "DIERR_INCOMPLETEEFFECT: effect not downloaded, essential information missing"; break;
      case DIERR_NOTBUFFERED:    s = "DIERR_NOTBUFFERED: Attempted to read buffered device data from a device that is not buffered"; break;
      case DIERR_EFFECTPLAYING:  s = "DIERR_EFFECTPLAYING: connot modify params of playing effect"; break;
      default: s = "DIERR_unknown ???";
   }
   static char buff[200];
   sprintf(buff, "%s: %s", pre, s);
   return (buff);
}   
#endif

